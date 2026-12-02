import 'package:file_selector/file_selector.dart';
import 'package:flutter/material.dart';

import '../design.dart';
import '../l10n.dart';
import '../recognition/model_repository.dart';
import '../recognition/model_store.dart';
import '../theme.dart';
import '../widgets.dart';

/// Desktop screen for the recognition model packages.
///
/// It is built against [ModelRepository]; the app mounts it with
/// [LocalModelRepository], which reads and writes real folders. The design
/// preview and the widget tests pass [FakeModelRepository] and `preview: true`,
/// which shows a banner, because pretending a model is installed would be a
/// lie.
class ModelManagerPage extends StatefulWidget {
  const ModelManagerPage({
    super.key,
    required this.l10n,
    required this.repository,
    this.desktop = true,
    this.preview = false,
  });

  final L10n l10n;
  final ModelRepository repository;

  /// Import from file is offered only on a desktop build.
  final bool desktop;

  /// Keeps the "sample repository" banner for the design preview and tests.
  final bool preview;

  @override
  State<ModelManagerPage> createState() => _ModelManagerPageState();
}

class _ModelManagerPageState extends State<ModelManagerPage> {
  List<RecognitionModel>? _models;
  String? _error;
  String? _busyId;
  final Map<String, String> _speedResult = {};

  @override
  void initState() {
    super.initState();
    _load();
  }

  Future<void> _load() async {
    setState(() {
      _models = null;
      _error = null;
    });
    try {
      final models = await widget.repository.list();
      if (!mounted) return;
      setState(() => _models = models);
    } catch (e) {
      if (!mounted) return;
      setState(() => _error = _message(e));
    }
  }

  String _message(Object error) => switch (error) {
    ModelActionException(:final messageKey) => widget.l10n.t(messageKey),
    ModelStoreException(:final messageKey) => widget.l10n.t(messageKey),
    _ => widget.l10n.t('ui.model_install_failed'),
  };

  Future<void> _run(
    RecognitionModel model,
    Future<RecognitionModel> Function() action,
  ) async {
    setState(() {
      _busyId = model.id;
      _error = null;
    });
    try {
      await action();
      final models = await widget.repository.list();
      if (!mounted) return;
      setState(() {
        _models = models;
        _busyId = null;
      });
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _busyId = null;
        _error = _message(e);
      });
    }
  }

  Future<void> _testSpeed(RecognitionModel model) async {
    setState(() {
      _busyId = model.id;
      _error = null;
    });
    try {
      final ms = await widget.repository.testSpeed(model.id);
      if (!mounted) return;
      setState(() {
        _busyId = null;
        _speedResult[model.id] = widget.l10n.t('ui.model_test_result', {
          'ms': '$ms',
        });
      });
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _busyId = null;
        _error = _message(e);
      });
    }
  }

  /// A package only counts as licensed when it names a licence the app can
  /// show. An imported folder often carries no licence file, and "check the
  /// package licence" is not a licence.
  bool _licenseVerified(RecognitionModel model) {
    final value = model.license.trim().toLowerCase();
    if (value.isEmpty) return false;
    return !value.contains('unknown') &&
        !value.contains('check') &&
        !value.contains('unverified');
  }

  int get _installedCount => (_models ?? const <RecognitionModel>[])
      .where(
        (model) =>
            model.status == ModelStatus.active ||
            model.status == ModelStatus.installed,
      )
      .length;

  int get _installedMb => (_models ?? const <RecognitionModel>[])
      .where(
        (model) =>
            model.status == ModelStatus.active ||
            model.status == ModelStatus.installed,
      )
      .fold(0, (sum, model) => sum + model.sizeMb);

  /// The licence gate from plan 5.10: a package is never activated silently.
  Future<void> _activate(RecognitionModel model) async {
    final l = widget.l10n;
    final verified = _licenseVerified(model);
    final confirmed = await showDialog<bool>(
      context: context,
      builder: (context) {
        final c = context.colors;
        final theme = Theme.of(context).textTheme;
        return AlertDialog(
          title: Text(l.t('ui.model_license_gate_title')),
          content: Column(
            mainAxisSize: MainAxisSize.min,
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Text(
                model.name,
                style: theme.titleSmall?.copyWith(fontWeight: FontWeight.w700),
              ),
              const SizedBox(height: 8),
              Text(
                verified
                    ? l.t('ui.model_license_gate_body', {
                        'licence': model.license,
                      })
                    : l.t('ui.model_license_gate_unknown'),
                style: theme.bodyMedium?.copyWith(height: 1.55),
              ),
              if (!verified) ...[
                const SizedBox(height: 12),
                Row(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Icon(
                      Icons.warning_amber_rounded,
                      size: 18,
                      color: c.warning,
                    ),
                    const SizedBox(width: 8),
                    Expanded(
                      child: Text(
                        l.t('ui.model_license_unverified'),
                        style: theme.bodySmall?.copyWith(color: c.warning),
                      ),
                    ),
                  ],
                ),
              ],
            ],
          ),
          actions: [
            TextButton(
              onPressed: () => Navigator.of(context).pop(false),
              child: Text(l.t('ui.cancel')),
            ),
            FilledButton(
              onPressed: () => Navigator.of(context).pop(true),
              child: Text(l.t('ui.model_activate')),
            ),
          ],
        );
      },
    );
    if (confirmed != true) return;
    await _run(model, () => widget.repository.activate(model.id));
  }

  Future<void> _import() async {
    try {
      final path = await getDirectoryPath(
        confirmButtonText: widget.l10n.t('ui.model_import_choose'),
      );
      if (path == null) return;
      setState(() {
        _busyId = 'import';
        _error = null;
      });
      await widget.repository.importFromFile(path);
      final models = await widget.repository.list();
      if (!mounted) return;
      setState(() {
        _models = models;
        _busyId = null;
      });
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _busyId = null;
        _error = _message(e);
      });
    }
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    final c = context.colors;
    return Directionality(
      textDirection: l.isRtl ? TextDirection.rtl : TextDirection.ltr,
      child: Scaffold(
        appBar: AppBar(title: Text(l.t('ui.model_manager_title'))),
        body: Container(
          decoration: pageBackground(c),
          child: SafeArea(
            child: Center(
              child: ConstrainedBox(
                constraints: const BoxConstraints(maxWidth: 820),
                child: ListView(
                  padding: const EdgeInsets.fromLTRB(20, 20, 20, 40),
                  children: [
                    // The AppBar already carries the title; this line adds the
                    // one-sentence explanation without saying it twice.
                    Text(
                      l.t('ui.model_manager_subtitle'),
                      style: Theme.of(context).textTheme.bodyMedium
                          ?.copyWith(color: c.muted),
                    ),
                    if (_models != null && _installedCount > 0) ...[
                      const SizedBox(height: OdeSpace.sm),
                      Text(
                        l.t('ui.model_disk_usage', {
                          'count': '$_installedCount',
                          'mb': '$_installedMb',
                        }),
                        style: Theme.of(context).textTheme.bodySmall
                            ?.copyWith(color: c.muted),
                      ),
                    ],
                    const SizedBox(height: OdeSpace.lg),
                    if (widget.preview) ...[
                      SoftCard(
                        padding: const EdgeInsets.all(OdeSpace.lg),
                        child: Row(
                          crossAxisAlignment: CrossAxisAlignment.start,
                          children: [
                            Icon(
                              Icons.science_outlined,
                              size: 18,
                              color: c.accent,
                            ),
                            const SizedBox(width: OdeSpace.md),
                            Expanded(
                              child: Text(
                                l.t('ui.model_preview_notice'),
                                style: Theme.of(context).textTheme.bodySmall,
                              ),
                            ),
                          ],
                        ),
                      ),
                      const SizedBox(height: OdeSpace.lg),
                    ],
                    if (_error != null) ...[
                      ErrorBanner(
                        title: l.t('ui.model_action_failed'),
                        message: _error!,
                        hint: l.t('ui.model_fallback_note'),
                        onRetry: _load,
                        retryLabel: l.t('ui.try_again'),
                      ),
                      const SizedBox(height: OdeSpace.lg),
                    ],
                    if (_models == null)
                      const LoadingSkeleton(
                        lines: 6,
                        label: 'Loading the model list',
                      )
                    else ...[
                      for (final model in _models!)
                        Padding(
                          padding: const EdgeInsets.only(bottom: OdeSpace.md),
                          child: _ModelCard(
                            model: model,
                            l10n: l,
                            busy: _busyId == model.id,
                            speedResult: _speedResult[model.id],
                            onInstall: () => _run(model, () {
                              return widget.repository.install(model.id);
                            }),
                            onActivate: () => _activate(model),
                            licenseVerified: _licenseVerified(model),
                            onRemove: () => _run(model, () {
                              return widget.repository.remove(model.id);
                            }),
                            onTestSpeed: () => _testSpeed(model),
                          ),
                        ),
                      if (widget.desktop)
                        Align(
                          alignment: AlignmentDirectional.centerStart,
                          child: OutlinedButton.icon(
                            onPressed: _busyId == null ? _import : null,
                            icon: const Icon(
                              Icons.file_open_outlined,
                              size: 18,
                            ),
                            label: Text(l.t('ui.model_import')),
                            style: OutlinedButton.styleFrom(
                              minimumSize: const Size(0, OdeTarget.min),
                            ),
                          ),
                        ),
                    ],
                  ],
                ),
              ),
            ),
          ),
        ),
      ),
    );
  }
}

class _ModelCard extends StatelessWidget {
  const _ModelCard({
    required this.model,
    required this.l10n,
    required this.busy,
    required this.onInstall,
    required this.onActivate,
    required this.onRemove,
    required this.onTestSpeed,
    required this.licenseVerified,
    this.speedResult,
  });

  final RecognitionModel model;
  final L10n l10n;
  final bool busy;
  final String? speedResult;
  final VoidCallback onInstall;
  final VoidCallback onActivate;
  final VoidCallback onRemove;
  final VoidCallback onTestSpeed;
  final bool licenseVerified;

  String get _statusKey => switch (model.status) {
    ModelStatus.active => 'ui.model_status_active',
    ModelStatus.installed => 'ui.model_status_installed',
    ModelStatus.available => 'ui.model_status_available',
    ModelStatus.incompatible => 'ui.model_status_incompatible',
  };

  @override
  Widget build(BuildContext context) {
    final l = l10n;
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final statusTone = switch (model.status) {
      ModelStatus.active => c.success,
      ModelStatus.installed => c.accent,
      ModelStatus.available => c.muted,
      ModelStatus.incompatible => c.warning,
    };

    Widget meta(String key, String value) => Row(
      mainAxisSize: MainAxisSize.min,
      children: [
        Text('${l.t(key)}: ', style: theme.bodySmall?.copyWith(color: c.muted)),
        Flexible(
          child: Text(value, style: theme.bodySmall?.copyWith(color: c.text)),
        ),
      ],
    );

    final actions = <Widget>[];
    if (model.status == ModelStatus.available) {
      actions.add(
        FilledButton.icon(
          onPressed: busy ? null : onInstall,
          icon: const Icon(Icons.download_rounded, size: 18),
          label: Text(l.t('ui.model_install')),
        ),
      );
    }
    if (model.status == ModelStatus.installed) {
      actions.add(
        FilledButton.icon(
          onPressed: busy ? null : onActivate,
          icon: const Icon(Icons.check_circle_outline_rounded, size: 18),
          label: Text(l.t('ui.model_activate')),
        ),
      );
      actions.add(
        OutlinedButton.icon(
          onPressed: busy ? null : onRemove,
          icon: const Icon(Icons.delete_outline_rounded, size: 18),
          label: Text(l.t('ui.model_remove')),
        ),
      );
    }
    if (model.status != ModelStatus.incompatible) {
      actions.add(
        OutlinedButton.icon(
          onPressed: busy ? null : onTestSpeed,
          icon: const Icon(Icons.speed_rounded, size: 18),
          label: Text(l.t('ui.model_test_speed')),
        ),
      );
    }

    return SoftCard(
      padding: const EdgeInsets.all(OdeSpace.lg),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      model.name,
                      style: theme.titleMedium?.copyWith(
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                    const SizedBox(height: 2),
                    Text(
                      model.family,
                      style: theme.bodySmall?.copyWith(color: c.muted),
                    ),
                  ],
                ),
              ),
              const SizedBox(width: OdeSpace.sm),
              TypeBadge(
                l.t(_statusKey),
                icon: model.status == ModelStatus.active
                    ? Icons.check_rounded
                    : Icons.inventory_2_outlined,
                tone: statusTone,
              ),
            ],
          ),
          if (!licenseVerified) ...[
            const SizedBox(height: OdeSpace.sm),
            Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Icon(Icons.warning_amber_rounded, size: 16, color: c.warning),
                const SizedBox(width: OdeSpace.sm),
                Expanded(
                  child: Text(
                    l.t('ui.model_license_unverified'),
                    style: theme.bodySmall?.copyWith(color: c.warning),
                  ),
                ),
              ],
            ),
          ],
          const SizedBox(height: OdeSpace.md),
          Text(
            l.t(model.descriptionKey),
            style: theme.bodySmall?.copyWith(height: 1.6),
          ),
          const SizedBox(height: OdeSpace.md),
          Wrap(
            spacing: OdeSpace.lg,
            runSpacing: OdeSpace.sm,
            children: [
              meta('ui.model_size', '${model.sizeMb} MB'),
              meta('ui.model_ram', '${model.ramMb} MB'),
              meta(
                'ui.model_license',
                licenseVerified
                    ? model.license
                    : l.t('ui.model_license_unknown_value'),
              ),
              meta('ui.model_accuracy', model.accuracy),
              meta('ui.model_speed', '${model.speedMs} ms'),
            ],
          ),
          if (model.status == ModelStatus.incompatible &&
              model.incompatibilityKey != null) ...[
            const SizedBox(height: OdeSpace.md),
            Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Icon(Icons.info_outline_rounded, size: 16, color: c.warning),
                const SizedBox(width: OdeSpace.sm),
                Expanded(
                  child: Text(
                    l.t(model.incompatibilityKey!),
                    style: theme.bodySmall?.copyWith(color: c.warning),
                  ),
                ),
              ],
            ),
          ],
          if (speedResult != null) ...[
            const SizedBox(height: OdeSpace.sm),
            Text(
              speedResult!,
              style: theme.bodySmall?.copyWith(color: c.success),
            ),
          ],
          if (actions.isNotEmpty) ...[
            const SizedBox(height: OdeSpace.md),
            if (busy)
              const SizedBox(
                width: 20,
                height: 20,
                child: CircularProgressIndicator(strokeWidth: 2),
              )
            else
              Wrap(
                spacing: OdeSpace.sm,
                runSpacing: OdeSpace.sm,
                children: actions,
              ),
          ],
        ],
      ),
    );
  }
}
