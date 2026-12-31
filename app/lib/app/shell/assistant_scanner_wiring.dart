part of '../../main.dart';

extension _MainAssistantScannerWiring on HomeScreenState {
  void _configureAssistantController() {
    final controller = _assistantController;
    if (controller == null) return;
    controller.configure(
      activeModelId: widget.settings.activeModelId,
      storage: widget.assistantStorage,
      llmThreads: widget.settings.llmThreads,
      llmMaxCtx: widget.settings.llmMaxCtx,
    );
  }

  /// Wraps a page with the shell's global assistant so every route can read
  /// the current page and open the same model controller.
  Widget _withAssistantHost({
    required L10n l10n,
    required Map<String, dynamic> Function() contextProvider,
    required Widget child,
    bool hideOnAssistantPage = false,
    bool hideFloatingButton = false,
  }) {
    return GlobalAssistantHost(
      l10n: l10n,
      enabled: widget.settings.assistantEnabled,
      floatingButton: widget.settings.showAssistantFloatingButton,
      controller: _assistantController,
      hideOnAssistantPage: hideOnAssistantPage,
      hideFloatingButton: hideFloatingButton,
      contextProvider: contextProvider,
      activeModelId: widget.settings.activeModelId,
      llmThreads: widget.settings.llmThreads,
      llmMaxCtx: widget.settings.llmMaxCtx,
      hfHost: widget.settings.hfHost,
      hfToken: widget.settings.hfToken,
      storage: widget.assistantStorage,
      onActiveModelChanged: widget.settings.setActiveModelId,
      onHfHostChanged: widget.settings.setHfHost,
      onHfTokenChanged: widget.settings.setHfToken,
      notebookEnvProvider: () =>
          _notebookWorkspace.controller.session.snapshot().toJson(),
      child: child,
    );
  }

  /// Opens the hosted study library in the in-app browser, or in the system
  /// browser where no WebView implementation is registered. A failed external
  /// launch is reported without disturbing the current page.
  Future<void> _openStudySite({String? articleId}) async {
    final l10n = L10n(widget.settings.locale);
    final palette = OdePalette.byId(widget.settings.palette);
    final dark = palette.isDark;
    if (StudySiteLauncher.supportsInAppWebView) {
      await Navigator.of(context).push(
        MaterialPageRoute<void>(
          builder: (_) => _withAssistantHost(
            l10n: l10n,
            hideFloatingButton: true,
            contextProvider: () => <String, dynamic>{
              'title': l10n.t(I18nKeys.ui_study_library),
              'page': 'study_library',
              if (articleId != null) 'article_id': articleId,
            },
            child: StudyBrowserPage(
              l10n: l10n,
              darkMode: dark,
              colors: OdeColors.themed(
                palette: palette,
                dark: dark,
                highContrast: widget.settings.highContrast,
              ),
              articleId: articleId,
              onTryExpression: _openNotebookWithInitial,
            ),
          ),
        ),
      );
      return;
    }
    final opened = await StudySiteLauncher.openExternal(
      articleId: articleId,
      darkMode: dark,
    );
    if (opened || !mounted) return;
    ScaffoldMessenger.of(context)
        .showSnackBar(SnackBar(content: Text(l10n.t(I18nKeys.ui_study_site_failed))));
  }

  /// Opens the assistant with the exact problem, core steps and answer from a
  /// solved result so it can explain them without recomputing or guessing.
  void _explainWithAssistant(AssistantExplainRequest request) {
    _open(
      kAssistantPage,
      assistantSeed: AssistantSeed(
        problem: request.problem,
        steps: request.steps,
        result: request.result,
        fields: request.fields,
        workbench: request.workbench,
        typeLabel: request.typeLabel,
      ),
    );
  }

  Future<void> _scanFromHome(ScanSource source) async {
    final l10n = L10n(widget.settings.locale);
    final outcome = await scanExpression(context, l10n: l10n, source: source);
    if (outcome == null || !mounted) return;
    // Every reading goes to the notebook, which hands it to the exact kernel
    // and keeps the expression in an editable cell.
    _open(kNotebookPage, seed: outcome.text);
  }

  Future<void> _scanIntoNotebook(ScanSource source) async {
    final l10n = L10n(widget.settings.locale);
    final outcome = await scanExpression(context, l10n: l10n, source: source);
    if (outcome == null || !mounted) return;
    // Every reading goes to the notebook, which hands it to the exact kernel
    // and keeps the expression in an editable cell. When the reader is
    // already looking at Home or Notebook it lands in place; from anywhere
    // else it opens the notebook destination.
    if (_index == 0 ||
        _index == kNotebookPage ||
        _index == kUniversalSolverPage) {
      await _notebookWorkspace.appendSeed(outcome.text);
      return;
    }
    _open(kNotebookPage, seed: outcome.text);
  }

  /// A file dropped on the window is an immediate request to read it. Any open
  /// source sheet or dialog is dismissed first so the review page is the only
  /// thing in front of Home.
  Future<void> _onDesktopDrop(String path) async {
    final image = await _desktopImport.readPath(path);
    if (!mounted) return;
    if (image == null) {
      final l10n = L10n(widget.settings.locale);
      ScaffoldMessenger.of(context)
          .showSnackBar(SnackBar(content: Text(l10n.t(I18nKeys.scan_error_image))));
      return;
    }
    Navigator.of(context).popUntil((route) => route.isFirst);
    // The native drop call is fire-and-forget: keep the review route running
    // without holding the platform message open for the whole scan.
    unawaited(_scanImported(image.bytes));
  }

  Future<void> _scanImported(Uint8List bytes) async {
    final l10n = L10n(widget.settings.locale);
    final outcome = await scanExpression(
      context,
      l10n: l10n,
      initialBytes: bytes,
    );
    if (outcome == null || !mounted) return;
    _open(kNotebookPage, seed: outcome.text);
  }

  Map<String, dynamic> _assistantContext(L10n l10n) {
    final fields = <String, dynamic>{};
    final scanFields = _scanFields;
    if (scanFields != null) {
      for (final entry in scanFields.entries) {
        if (entry.value.trim().isNotEmpty) fields[entry.key] = entry.value;
      }
    }
    final visible = _pageReading.snapshot;
    final article = _curriculumArticles[_index];
    final context = <String, dynamic>{
      'title': _screenTitle(l10n),
      'page_id': _index,
      if (fields.isNotEmpty) 'fields': fields,
      if (visible.isNotEmpty) 'visible_result': visible,
    };
    if (article != null) {
      context['article'] = <String, dynamic>{
        'title': article.title(l10n),
        'idea': article.idea(l10n),
        'standard_form': article.standard.plain,
        'pitfall': article.pitfall(l10n),
      };
    }
    if (_index == kNotebookPage || _index == kUniversalSolverPage) {
      final cells = <Map<String, dynamic>>[];
      for (final cell in _notebookWorkspace.controller.cells) {
        final source = cell.source.trim();
        if (source.isEmpty && cell.outputs.isEmpty) continue;
        final outputs = <String>[];
        for (final output in cell.outputs) {
          final text = output.result?.resultExpr.isNotEmpty == true
              ? output.result!.resultExpr
              : output.text;
          if (text.trim().isNotEmpty) outputs.add(text.trim());
        }
        cells.add(<String, dynamic>{
          if (source.isNotEmpty) 'source': source,
          if (outputs.isNotEmpty) 'outputs': outputs,
        });
      }
      if (cells.isNotEmpty) {
        context['notebook'] = <String, dynamic>{
          'cells': cells.length > 12 ? cells.sublist(cells.length - 12) : cells,
        };
      }
    }
    return context;
  }
}
