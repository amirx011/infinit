import 'dart:async';
import 'dart:io';

import 'package:flutter/services.dart';

import 'llm_engine.dart';

/// Device memory tier that controls safe context, thread count and load policy.
enum ResourceTier {
  lowMemory('low-memory'),
  balanced('balanced'),
  highCapability('high-capability');

  const ResourceTier(this.wireName);

  final String wireName;
}

enum ModelLoadPolicy {
  conservative('conservative'),
  standard('standard'),
  generous('generous');

  const ModelLoadPolicy(this.wireName);

  final String wireName;
}

class ModelLoadDecision {
  const ModelLoadDecision({
    required this.allowed,
    this.code = '',
    this.message = '',
    this.confirmRequired = false,
  });

  final bool allowed;
  final String code;
  final String message;
  final bool confirmRequired;
}

/// Resolved resource budget derived from real device RAM and CPU cores.
class ResourceProfile {
  const ResourceProfile({
    required this.tier,
    required this.totalRamMb,
    required this.availableRamMb,
    required this.cpuCores,
    required this.vulkan,
    required this.maxContextTokens,
    required this.defaultThreads,
    required this.maxThreads,
    required this.maxModelRamMb,
    required this.loadPolicy,
    required this.autoUnloadOnBackground,
    required this.requireConfirmation,
  });

  final ResourceTier tier;
  final int totalRamMb;
  final int availableRamMb;
  final int cpuCores;
  final bool vulkan;
  final int maxContextTokens;
  final int defaultThreads;
  final int maxThreads;
  final int maxModelRamMb;
  final ModelLoadPolicy loadPolicy;
  final bool autoUnloadOnBackground;
  final bool requireConfirmation;

  static const unknown = ResourceProfile(
    tier: ResourceTier.balanced,
    totalRamMb: 0,
    availableRamMb: 0,
    cpuCores: 1,
    vulkan: false,
    maxContextTokens: 8192,
    defaultThreads: 1,
    maxThreads: 4,
    maxModelRamMb: 0,
    loadPolicy: ModelLoadPolicy.standard,
    autoUnloadOnBackground: true,
    requireConfirmation: false,
  );

  factory ResourceProfile.fromStats({
    required int totalRamMb,
    required int availableRamMb,
    required int cpuCores,
    bool vulkan = false,
  }) {
    final total = totalRamMb < 0 ? 0 : totalRamMb;
    final available = availableRamMb < 0 ? 0 : availableRamMb;
    final cores = cpuCores < 1 ? 1 : cpuCores;
    final tier = classify(
      totalRamMb: total,
      availableRamMb: available,
      cpuCores: cores,
    );
    late final int maxCtx;
    late final int defaultThreads;
    late final int maxThreads;
    late final double ramFactor;
    late final ModelLoadPolicy policy;
    late final bool confirm;
    switch (tier) {
      case ResourceTier.lowMemory:
        maxCtx = 2048;
        maxThreads = 2;
        defaultThreads = cores > 1 ? 2 : 1;
        ramFactor = 0.5;
        policy = ModelLoadPolicy.conservative;
        confirm = true;
      case ResourceTier.balanced:
        maxCtx = 8192;
        maxThreads = 4;
        defaultThreads = cores - 1 < 1
            ? 1
            : (cores - 1 > 4 ? 4 : cores - 1);
        ramFactor = 0.65;
        policy = ModelLoadPolicy.standard;
        confirm = false;
      case ResourceTier.highCapability:
        maxCtx = 16384;
        maxThreads = 8;
        defaultThreads = cores - 1 < 1
            ? 1
            : (cores - 1 > 6 ? 6 : cores - 1);
        ramFactor = 0.8;
        policy = ModelLoadPolicy.generous;
        confirm = false;
    }
    final effectiveRam = available > 0 ? available : total;
    final maxModelRam = effectiveRam > 0
        ? (effectiveRam * ramFactor).floor()
        : 0;
    return ResourceProfile(
      tier: tier,
      totalRamMb: total,
      availableRamMb: available,
      cpuCores: cores,
      vulkan: vulkan,
      maxContextTokens: maxCtx,
      defaultThreads: defaultThreads,
      maxThreads: maxThreads,
      maxModelRamMb: maxModelRam,
      loadPolicy: policy,
      autoUnloadOnBackground: true,
      requireConfirmation: confirm,
    );
  }

  static ResourceTier classify({
    required int totalRamMb,
    required int availableRamMb,
    required int cpuCores,
  }) {
    if (totalRamMb <= 0) return ResourceTier.balanced;
    if (totalRamMb <= 4096 ||
        (availableRamMb > 0 && availableRamMb <= 1024)) {
      return ResourceTier.lowMemory;
    }
    if (totalRamMb >= 12288 && cpuCores >= 6) {
      return ResourceTier.highCapability;
    }
    return ResourceTier.balanced;
  }

  /// Clamps a requested model context to the safe tier ceiling.
  int clampContext(int requested) {
    final base = requested <= 0 ? 4096 : requested;
    return base > maxContextTokens ? maxContextTokens : base;
  }

  /// Resolves configured threads, defaulting to the tier recommendation and
  /// never exceeding the tier ceiling.
  int resolveThreads(int configured) {
    final base = configured <= 0 ? defaultThreads : configured;
    final clamped = base < 1 ? 1 : base;
    return clamped > maxThreads ? maxThreads : clamped;
  }

  /// Conservative RAM estimate for models that only carry an on-disk size.
  /// Adds 25% headroom for the KV cache and runtime buffers.
  static int estimateMinRamMbForFileSize(int fileSizeBytes) {
    if (fileSizeBytes <= 0) return 0;
    const bytesPerMb = 1024 * 1024;
    return (fileSizeBytes * 5 + bytesPerMb * 4 - 1) ~/ (bytesPerMb * 4);
  }

  ModelLoadDecision evaluateLoad({
    int requiredRamMb = 0,
    int fileSizeBytes = 0,
  }) {
    final effectiveRequiredRamMb = requiredRamMb > 0
        ? requiredRamMb
        : estimateMinRamMbForFileSize(fileSizeBytes);
    if (effectiveRequiredRamMb > 0 &&
        maxModelRamMb > 0 &&
        effectiveRequiredRamMb > maxModelRamMb) {
      return ModelLoadDecision(
        allowed: false,
        code: 'OUT_OF_MEMORY',
        message:
            'model needs ${effectiveRequiredRamMb}MB but profile allows '
            '${maxModelRamMb}MB (${tier.wireName})',
      );
    }
    final confirm =
        requireConfirmation &&
        effectiveRequiredRamMb > 0 &&
        availableRamMb > 0 &&
        effectiveRequiredRamMb > (availableRamMb * 0.35).floor();
    return ModelLoadDecision(allowed: true, confirmRequired: confirm);
  }

  Map<String, dynamic> toJson() => {
    'tier': tier.wireName,
    'total_ram_mb': totalRamMb,
    'avail_ram_mb': availableRamMb,
    'cpu_cores': cpuCores,
    'vulkan': vulkan,
    'max_context_tokens': maxContextTokens,
    'default_threads': defaultThreads,
    'max_threads': maxThreads,
    'max_model_ram_mb': maxModelRamMb,
    'load_policy': loadPolicy.wireName,
    'auto_unload_on_background': autoUnloadOnBackground,
    'require_confirmation': requireConfirmation,
  };

  @override
  String toString() =>
      'ResourceProfile(${tier.wireName}, ${totalRamMb}MB total, '
      '${availableRamMb}MB avail, $cpuCores cores, ctx $maxContextTokens)';
}

typedef ResourceMeminfoReader = Future<String?> Function();
typedef ResourceMemoryInfoFetcher = Future<Map<String, dynamic>?> Function();

/// Detects the real device budget: `/proc/meminfo` on Linux and Android's
/// native ActivityManager/device caps through [MethodChannel].
class ResourceProfileDetector {
  const ResourceProfileDetector({
    this.channel,
    this.meminfoReader,
    this.memoryInfoFetcher,
    this.numberOfProcessors,
  });

  static const channelName = 'ir.infinit/memory';

  final MethodChannel? channel;
  final ResourceMeminfoReader? meminfoReader;
  final ResourceMemoryInfoFetcher? memoryInfoFetcher;
  final int? numberOfProcessors;

  Future<ResourceProfile> detect({LlmEngine? engine}) async {
    var total = 0;
    var available = 0;
    var cores = numberOfProcessors ?? Platform.numberOfProcessors;
    var vulkan = false;

    if (Platform.isAndroid || memoryInfoFetcher != null) {
      final map = await _readAndroidMemory();
      total = _asInt(map?['total_ram_mb']);
      available = _asInt(map?['avail_ram_mb']);
      final reportedCores = _asInt(map?['cpu_cores']);
      if (reportedCores > 0) cores = reportedCores;
      vulkan = map?['vulkan'] == true;
    } else if (Platform.isLinux) {
      final raw = await (meminfoReader ?? _readProcMeminfo)();
      if (raw != null) {
        final parsed = parseMeminfo(raw);
        total = parsed['total_ram_mb'] ?? 0;
        available = parsed['avail_ram_mb'] ?? 0;
      }
    }

    if ((total <= 0 || available <= 0) && engine != null) {
      try {
        final caps = await engine.getDeviceCaps();
        if (total <= 0) total = caps.totalRamMb;
        if (available <= 0) available = caps.availRamMb;
        if (cores <= 0 && caps.cpuCores > 0) cores = caps.cpuCores;
        vulkan = vulkan || caps.vulkan;
      } catch (_) {
        // Fall back to whatever the OS probe found.
      }
    }
    if (cores <= 0) cores = 1;
    return ResourceProfile.fromStats(
      totalRamMb: total,
      availableRamMb: available,
      cpuCores: cores,
      vulkan: vulkan,
    );
  }

  Future<Map<String, dynamic>?> _readAndroidMemory() async {
    final fetcher = memoryInfoFetcher;
    if (fetcher != null) return fetcher();
    try {
      final raw = await (channel ?? const MethodChannel(channelName))
          .invokeMethod<Object?>('memory_info');
      if (raw is Map) return Map<String, dynamic>.from(raw);
    } catch (_) {
      // The engine device caps fallback is tried by detect().
    }
    return null;
  }

  static Future<String?> _readProcMeminfo() async {
    try {
      return await File('/proc/meminfo').readAsString();
    } catch (_) {
      return null;
    }
  }

  static Map<String, int> parseMeminfo(String raw) {
    int? read(String key) {
      final match = RegExp('^$key:\\s*(\\d+)\\s*kB', multiLine: true, caseSensitive: false)
          .firstMatch(raw);
      if (match == null) return null;
      final kb = int.tryParse(match.group(1) ?? '');
      return kb == null ? null : kb ~/ 1024;
    }

    final total = read('MemTotal') ?? 0;
    final available = read('MemAvailable') ?? read('MemFree') ?? 0;
    return {
      'total_ram_mb': total,
      'avail_ram_mb': available,
    };
  }

  static int _asInt(Object? value) {
    if (value is int) return value;
    if (value is num) return value.toInt();
    return int.tryParse('${value ?? ''}') ?? 0;
  }
}
