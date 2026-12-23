import 'dart:async';

import 'package:flutter/services.dart';
import 'package:flutter/widgets.dart';

import 'assistant_engine_controller.dart';
import 'resource_profile.dart';

/// Bridges Android's real `onTrimMemory` callbacks and Flutter lifecycle
/// pressure events to the shared local model controller.
///
/// A model is unloaded when the OS reports memory pressure, when the app moves
/// to the background, or when the controller's idle timer fires.  All unloads
/// are idempotent and run off the UI isolate through the engine worker.
class ModelMemoryLifecycle extends ChangeNotifier with WidgetsBindingObserver {
  ModelMemoryLifecycle({
    required this.controller,
    ResourceProfile? profile,
    MethodChannel? channel,
    this.listenToChannel = true,
    this.autoUnloadOnBackground = true,
    this.trimUnloadThreshold = 10,
    this.attachObserver = true,
  }) : profile = profile ?? controller.resourceProfile,
       channel = channel ?? const MethodChannel(ResourceProfileDetector.channelName) {
    if (attachObserver) {
      try {
        WidgetsBinding.instance.addObserver(this);
        _observerAttached = true;
      } catch (_) {
        // Pure Dart tests may not initialise a Flutter binding.
      }
    }
    if (listenToChannel) {
      _installChannelHandler();
    }
  }

  final AssistantEngineController controller;
  ResourceProfile profile;
  final MethodChannel channel;
  final bool listenToChannel;
  final bool autoUnloadOnBackground;
  final int trimUnloadThreshold;
  final bool attachObserver;

  bool _observerAttached = false;
  bool _disposed = false;
  int unloadRequests = 0;
  int? lastTrimLevel;
  String lastReason = '';
  int? lastUnloadedAtMicros;

  ResourceProfile get _effectiveProfile =>
      controller.profileDetected ? controller.resourceProfile : profile;

  bool get observerAttached => _observerAttached;
  bool get disposed => _disposed;
  bool get isBackgroundUnloadEnabled =>
      autoUnloadOnBackground || _effectiveProfile.autoUnloadOnBackground;

  void _installChannelHandler() {
    channel.setMethodCallHandler((call) async {
      if (_disposed) return null;
      final args = call.arguments;
      switch (call.method) {
        case 'onTrimMemory':
          final level = args is int
              ? args
              : (args is num ? args.toInt() : int.tryParse('$args') ?? 0);
          await handleTrimLevel(level);
          return null;
        case 'onLowMemory':
          await handleLowMemory();
          return null;
        default:
          return null;
      }
    });
  }

  /// Updates the active resource profile (for example after async detection)
  /// so trim thresholds and background policy follow the real device tier.
  void setProfile(ResourceProfile next) {
    if (profile == next) return;
    profile = next;
    if (!_disposed) notifyListeners();
  }

  /// Handles an `onTrimMemory` level delivered from Android native code.
  Future<void> handleTrimLevel(int level) async {
    if (_disposed) return;
    lastTrimLevel = level;
    final threshold = _effectiveThreshold();
    if (level >= threshold) {
      await unloadLocalModel('trim_memory:$level');
    } else if (!_disposed) {
      notifyListeners();
    }
  }

  int _effectiveThreshold() {
    final tier = _effectiveProfile.tier;
    if (tier == ResourceTier.lowMemory) {
      return trimUnloadThreshold < 10 ? trimUnloadThreshold : 10;
    }
    if (tier == ResourceTier.highCapability) {
      return trimUnloadThreshold > 20 ? trimUnloadThreshold : 20;
    }
    return trimUnloadThreshold;
  }

  Future<void> handleLowMemory() => unloadLocalModel('low_memory');

  Future<void> unloadLocalModel(String reason) async {
    if (_disposed) return;
    if (!controller.isLoaded && !controller.isLoading) return;
    unloadRequests++;
    lastReason = reason;
    lastUnloadedAtMicros = DateTime.now().toUtc().microsecondsSinceEpoch;
    controller.cancelIdleUnload();
    if (!_disposed) notifyListeners();
    try {
      await controller.unloadModel();
    } catch (error) {
      debugPrint('Infinit assistant: memory unload failed: $error');
    }
  }

  @override
  void didHaveMemoryPressure() {
    unawaited(unloadLocalModel('memory_pressure'));
  }

  @override
  void didChangeAppLifecycleState(AppLifecycleState state) {
    if (!isBackgroundUnloadEnabled) return;
    switch (state) {
      case AppLifecycleState.paused:
      case AppLifecycleState.hidden:
      case AppLifecycleState.detached:
        unawaited(unloadLocalModel('background:${state.name}'));
      case AppLifecycleState.resumed:
      case AppLifecycleState.inactive:
        break;
    }
  }

  @override
  void dispose() {
    if (_disposed) return;
    _disposed = true;
    if (_observerAttached) {
      try {
        WidgetsBinding.instance.removeObserver(this);
      } catch (_) {}
      _observerAttached = false;
    }
    if (listenToChannel) {
      try {
        channel.setMethodCallHandler(null);
      } catch (_) {}
    }
    super.dispose();
  }
}
