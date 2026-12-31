part of 'model_manager_page.dart';

/// Hugging Face repositories usually list one family at several
/// quantizations; show the highest precision and largest variant first.
List<HfRepoFile> _sortHfFilesBestFirst(Iterable<HfRepoFile> files) {
  const order = [
    'Q8_0',
    'Q6_K',
    'Q5_K_M',
    'Q5_K_S',
    'Q4_K_XL',
    'Q4_K_M',
    'Q4_K_S',
    'IQ4_NL',
    'IQ4_XS',
    'Q4_0',
    'Q3_K_M',
    'Q3_K_S',
    'Q2_K',
  ];
  int quantRank(String name) {
    final upper = name.toUpperCase();
    for (var i = 0; i < order.length; i++) {
      if (upper.contains(order[i])) return i;
    }
    return order.length;
  }

  final out = files.toList();
  out.sort((a, b) {
    final qa = quantRank(a.name);
    final qb = quantRank(b.name);
    if (qa != qb) return qa.compareTo(qb);
    if (a.sizeBytes != b.sizeBytes) return b.sizeBytes.compareTo(a.sizeBytes);
    return a.name.compareTo(b.name);
  });
  return out;
}

mixin _ModelManagerHuggingFace on _ModelManagerStateBase {
  @override
  Future<void> _commitHfSettings() async {
    final host = normalizeHfHost(_hfHostController.text) ?? 'huggingface.co';
    final token = _hfTokenController.text.trim();
    var changed = false;
    if (host != _hfHost) {
      _hfHost = host;
      changed = true;
      await widget.onHfHostChanged?.call(host);
    }
    if (token != _hfToken) {
      _hfToken = token;
      changed = true;
      await widget.onHfTokenChanged?.call(token);
    }
    _downloader?.hfHost = _hfHost;
    _downloader?.hfToken = _hfToken;
    _hfDownloader?.hfHost = _hfHost;
    _hfDownloader?.hfToken = _hfToken;
    if (changed && mounted) setState(() {});
  }

  @override
  Future<void> _fetchHfFiles() async {
    final hf = _hfDownloader;
    if (hf == null || _hfLoading) return;
    final generation = ++_hfFetchGeneration;
    setState(() {
      _hfLoading = true;
      _hfError = null;
      _hfFiles = const [];
      _hfHasFetched = false;
    });
    try {
      await _commitHfSettings();
      if (!mounted || generation != _hfFetchGeneration) return;
      final input = _hfRepoController.text.trim();
      if (input.isEmpty) {
        setState(() {
          _hfLoading = false;
          _hfError = I18nKeys.assistant_hf_empty_repo;
          _hfHasFetched = false;
          _hfFiles = const [];
        });
        return;
      }
      final files = await hf.fetchRepoFiles(
        input,
        hfHost: _hfHost,
        hfToken: _hfToken,
      );
      if (!mounted || generation != _hfFetchGeneration) return;
      setState(() {
        _hfLoading = false;
        _hfFiles = _sortHfFilesBestFirst(files);
        _hfHasFetched = true;
      });
    } on ModelDownloadException catch (e) {
      if (!mounted || generation != _hfFetchGeneration) return;
      setState(() {
        _hfLoading = false;
        _hfError = e.code;
        _hfHasFetched = false;
      });
    } catch (_) {
      if (!mounted || generation != _hfFetchGeneration) return;
      setState(() {
        _hfLoading = false;
        _hfError = ModelDownloadException.networkError;
        _hfHasFetched = false;
      });
    }
  }

  @override
  Future<void> _downloadHfFile(HfRepoFile file) async {
    final hf = _hfDownloader;
    if (hf == null || _hfLoading) return;
    await _commitHfSettings();
    if (!mounted) return;
    final spec = file.toModelSpec(host: _hfHost);
    if (_busy.contains(spec.id)) return;
    setState(() {
      _busy.add(spec.id);
      _downloading.add(spec.id);
      _errors.remove(spec.id);
      _progress[spec.id] = (received: 0, total: spec.sizeBytes);
    });
    try {
      await hf.download(
        spec,
        onProgress: (received, total) {
          if (!mounted) return;
          setState(() {
            _progress[spec.id] = (
              received: received,
              total: total == null || total <= 0 ? null : total,
            );
          });
        },
      );
      if (!mounted) return;
      setState(() {
        _finishDownloadState(spec.id);
      });
      await _refreshInstalled();
    } on ModelDownloadException catch (e) {
      if (!mounted) return;
      final cancelled = e.code == ModelDownloadException.cancelled;
      setState(() {
        _finishDownloadState(spec.id, error: cancelled ? null : e.code);
      });
      if (cancelled) {
        ScaffoldMessenger.maybeOf(context)?.showSnackBar(
          SnackBar(content: Text(_l.t(I18nKeys.assistant_models_download_cancelled))),
        );
      }
    } catch (_) {
      if (!mounted) return;
      setState(() {
        _finishDownloadState(
          spec.id,
          error: ModelDownloadException.networkError,
        );
      });
    }
  }

  @override
  Widget _hfTab(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final hf = _hfDownloader;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SoftCard(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Text(
                _l.t(I18nKeys.assistant_hf_title),
                style: theme.titleMedium?.copyWith(fontWeight: FontWeight.w700),
              ),
              const SizedBox(height: OdeSpace.xs),
              Text(_l.t(I18nKeys.assistant_hf_subtitle), style: theme.bodySmall),
              const SizedBox(height: OdeSpace.lg),
              LayoutBuilder(
                builder: (context, constraints) {
                  final wide = constraints.maxWidth >= 540;
                  final hostField = TextField(
                    key: const ValueKey('hf-host-input'),
                    controller: _hfHostController,
                    onEditingComplete: _commitHfSettings,
                    onSubmitted: (_) => _commitHfSettings(),
                    decoration: InputDecoration(
                      labelText: _l.t(I18nKeys.assistant_hf_host),
                      hintText: _l.t(I18nKeys.assistant_hf_host_hint),
                      prefixIcon: Icon(Icons.public_rounded, color: c.muted),
                    ),
                  );
                  final tokenField = TextField(
                    key: const ValueKey('hf-token-input'),
                    controller: _hfTokenController,
                    obscureText: _obscureToken,
                    onEditingComplete: _commitHfSettings,
                    onSubmitted: (_) => _commitHfSettings(),
                    decoration: InputDecoration(
                      labelText: _l.t(I18nKeys.assistant_hf_token),
                      hintText: _l.t(I18nKeys.assistant_hf_token_hint),
                      prefixIcon: Icon(Icons.key_rounded, color: c.muted),
                      suffixIcon: IconButton(
                        tooltip: _l.t(
                          _obscureToken
                              ? I18nKeys.assistant_hf_show_token
                              : I18nKeys.assistant_hf_hide_token,
                        ),
                        onPressed: () =>
                            setState(() => _obscureToken = !_obscureToken),
                        icon: Icon(
                          _obscureToken
                              ? Icons.visibility_outlined
                              : Icons.visibility_off_outlined,
                        ),
                      ),
                    ),
                  );
                  if (!wide) {
                    return Column(
                      crossAxisAlignment: CrossAxisAlignment.stretch,
                      children: [
                        hostField,
                        const SizedBox(height: 12),
                        tokenField,
                      ],
                    );
                  }
                  return Row(
                    children: [
                      Expanded(child: hostField),
                      const SizedBox(width: 12),
                      Expanded(child: tokenField),
                    ],
                  );
                },
              ),
              const SizedBox(height: 12),
              TextField(
                key: const ValueKey('hf-repo-input'),
                controller: _hfRepoController,
                onSubmitted: (_) => _fetchHfFiles(),
                decoration: InputDecoration(
                  labelText: _l.t(I18nKeys.assistant_hf_repo),
                  hintText: _l.t(I18nKeys.assistant_hf_repo_hint),
                  prefixIcon: Icon(Icons.link_rounded, color: c.muted),
                ),
              ),
              const SizedBox(height: OdeSpace.md),
              FilledButton.icon(
                key: const ValueKey('hf-fetch'),
                onPressed: _hfLoading ? null : _fetchHfFiles,
                icon: const Icon(Icons.search_rounded, size: 18),
                label: Text(
                  _hfLoading
                      ? _l.t(I18nKeys.assistant_hf_fetching)
                      : _l.t(I18nKeys.assistant_hf_fetch),
                ),
              ),
              if (_hfLoading) ...[
                const SizedBox(height: OdeSpace.md),
                const LinearProgressIndicator(minHeight: 4),
              ],
              if (_hfError != null) _errorRow(context, _hfError!),
            ],
          ),
        ),
        const SizedBox(height: OdeSpace.lg),
        if (hf == null) const LoadingSkeleton(lines: 2),
        if (_hfHasFetched && _hfFiles.isEmpty && !_hfLoading)
          EmptyState(
            icon: Icons.search_off_rounded,
            title: _l.t(I18nKeys.assistant_hf_files_empty_title),
            message: _l.t(I18nKeys.assistant_hf_files_empty_message),
          ),
        for (final file in _hfFiles) ...[
          _hfFileCard(context, file),
          const SizedBox(height: OdeSpace.md),
        ],
      ],
    );
  }

  @override
  Widget _hfFileCard(BuildContext context, HfRepoFile file) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final spec = file.toModelSpec(host: _hfHost);
    final busy = _busy.contains(spec.id);
    final progress = _progress[spec.id];
    final error = _errors[spec.id];
    final total = progress?.total ?? spec.sizeBytes;
    final received = progress?.received ?? 0;
    final fraction = total > 0 ? (received / total).clamp(0.0, 1.0) : null;
    final meta = <String>[
      if (spec.quantization.isNotEmpty) spec.quantization,
      if (file.sizeBytes > 0) _formatSize(file.sizeBytes),
      if (file.sha256.isNotEmpty) 'SHA-256',
    ];
    return SoftCard(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Text(
            file.name,
            style: theme.titleSmall?.copyWith(fontWeight: FontWeight.w700),
          ),
          if (file.path != file.name) ...[
            const SizedBox(height: 2),
            Text(file.path, style: theme.bodySmall),
          ],
          if (meta.isNotEmpty) ...[
            const SizedBox(height: OdeSpace.sm),
            Wrap(
              spacing: OdeSpace.sm,
              runSpacing: OdeSpace.xs,
              children: [
                if (spec.quantization.isNotEmpty)
                  TypeBadge(
                    spec.quantization,
                    icon: Icons.tune_rounded,
                    tone: c.accent,
                  ),
                if (file.sizeBytes > 0)
                  TypeBadge(
                    _formatSize(file.sizeBytes),
                    icon: Icons.sd_storage_outlined,
                    tone: c.muted,
                  ),
                if (spec.minRamMb > 0)
                  TypeBadge(
                    '${spec.minRamMb} MB RAM',
                    icon: Icons.memory_rounded,
                    tone: _ramInsufficient(spec.minRamMb)
                        ? c.warning
                        : c.success,
                  ),
                if (file.sha256.isNotEmpty)
                  TypeBadge(
                    'SHA-256',
                    icon: Icons.verified_user_outlined,
                    tone: c.muted,
                  ),
              ],
            ),
          ],
          if (progress != null) ...[
            const SizedBox(height: OdeSpace.md),
            _ModelProgressPanel(
              fraction: fraction,
              label: _l.t(I18nKeys.assistant_models_downloading, {
                'received': _formatSize(received),
                'total': _formatSize(total),
              }),
            ),
          ],
          if (error != null) _errorRow(context, error),
          if (_ramInsufficient(spec.minRamMb))
            _ramBanner(context, spec.id, spec.minRamMb),
          const SizedBox(height: OdeSpace.md),
          Wrap(
            spacing: OdeSpace.sm,
            runSpacing: OdeSpace.sm,
            children: [
              FilledButton.icon(
                key: ValueKey('hf-download-${file.path}'),
                onPressed: busy ? null : () => _downloadHfFile(file),
                icon: const Icon(Icons.download_rounded, size: 18),
                label: Text(
                  busy
                      ? _l.t(I18nKeys.assistant_models_downloading_short)
                      : _l.t(I18nKeys.assistant_models_download),
                ),
              ),
              if (_downloading.contains(spec.id))
                OutlinedButton.icon(
                  key: ValueKey('hf-cancel-${file.path}'),
                  onPressed: () => _cancelDownload(spec.id),
                  icon: const Icon(Icons.close_rounded, size: 18),
                  label: Text(_l.t(I18nKeys.assistant_models_cancel_download)),
                ),
            ],
          ),
        ],
      ),
    );
  }
}
