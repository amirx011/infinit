// Built-in offline starter notebooks.  Each template is ordinary cells the
// reader can edit or run immediately; no network or bundled examples are
// needed.
import '../../../shared/i18n/l10n.dart';
import '../model/notebook_document.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

enum NotebookTemplate { blank, calculus, ode, linalg, probability }

String notebookTemplateTitleKey(NotebookTemplate template) {
  return switch (template) {
    NotebookTemplate.blank => I18nKeys.ui_notebook_template_blank,
    NotebookTemplate.calculus => I18nKeys.ui_notebook_template_calculus,
    NotebookTemplate.ode => I18nKeys.ui_notebook_template_ode,
    NotebookTemplate.linalg => I18nKeys.ui_notebook_template_linalg,
    NotebookTemplate.probability => I18nKeys.ui_notebook_template_probability,
  };
}

const _templateCells = <NotebookTemplate, List<String>>{
  NotebookTemplate.blank: [],
  NotebookTemplate.calculus: [
    'diff(x^3*sin(x), x)',
    'integral(x^2, x, 0, 1)',
    'lim(sin(x)/x, x->0)',
  ],
  NotebookTemplate.ode: ["dsolve(y' = x*y)", "y' + 2*y = exp(x)"],
  NotebookTemplate.linalg: ['det([[1, 2], [3, 4]])', '[[1, 2], [3, 4]]'],
  NotebookTemplate.probability: ['norm_cdf(0)', 'norm_cdf(1)'],
};

NotebookDocument buildNotebookTemplate(L10n l10n, NotebookTemplate template) {
  final document = NotebookDocument();
  if (template == NotebookTemplate.blank) {
    document.addCell();
    return document;
  }
  document.addCell(
    kind: NotebookCellKind.markdown,
    source: '# ${l10n.t(notebookTemplateTitleKey(template))}',
  );
  for (final source in _templateCells[template] ?? const <String>[]) {
    document.addCell(source: source);
  }
  return document;
}
