part of 'scan_flow.dart';

class _ErrorStrip extends StatelessWidget {
  const _ErrorStrip({required this.message});

  final String message;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Container(
      width: double.infinity,
      color: c.warningSoft,
      padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 10),
      child: Text(message, style: TextStyle(color: c.warning)),
    );
  }
}

class _ProcessingView extends StatefulWidget {
  const _ProcessingView({
    required this.l10n,
    required this.onCancel,
    required this.onManual,
    required this.stage,
  });

  final L10n l10n;
  final VoidCallback onCancel;
  final VoidCallback onManual;

  /// Reads the native stage counter, so the stepper names the stage the
  /// worker is actually inside instead of animating a decorative spinner.
  final int Function() stage;

  @override
  State<_ProcessingView> createState() => _ProcessingViewState();
}

class _ProcessingViewState extends State<_ProcessingView> {
  Timer? _poll;
  int _stage = 0;
  bool _slow = false;
  late final DateTime _started = DateTime.now();

  @override
  void initState() {
    super.initState();
    _tick();
    _poll = Timer.periodic(const Duration(milliseconds: 120), (_) => _tick());
  }

  void _tick() {
    final next = widget.stage();
    final slow =
        DateTime.now().difference(_started) > const Duration(seconds: 4);
    if (!mounted) return;
    if (next == _stage && slow == _slow) return;
    setState(() {
      _stage = next;
      _slow = slow;
    });
  }

  @override
  void dispose() {
    _poll?.cancel();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final l = widget.l10n;
    final stages = [
      l.t(I18nKeys.scan_stage_prepare),
      l.t(I18nKeys.scan_stage_recognize),
      l.t(I18nKeys.scan_stage_check),
    ];
    // Native stages are 1 (decode), 3 (encode/decode) and 6 (converted).
    const stageOf = [0, 0, 0, 1, 1, 1, 2];
    final active = _stage >= 0 && _stage < stageOf.length ? stageOf[_stage] : 0;
    return Center(
      child: ConstrainedBox(
        constraints: const BoxConstraints(maxWidth: 340),
        child: Column(
          mainAxisSize: MainAxisSize.min,
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            const LinearProgressIndicator(minHeight: 3),
            const SizedBox(height: 20),
            for (var i = 0; i < stages.length; i++)
              Padding(
                padding: const EdgeInsets.symmetric(vertical: 5),
                child: Row(
                  children: [
                    Icon(
                      i < active
                          ? Icons.check_circle
                          : i == active
                          ? Icons.radio_button_checked
                          : Icons.circle,
                      size: i == active ? 14 : 10,
                      color: i <= active ? c.accent : c.muted,
                    ),
                    const SizedBox(width: 10),
                    Text(
                      stages[i],
                      style: Theme.of(context).textTheme.bodyMedium?.copyWith(
                        color: i == active ? c.text : c.muted,
                        fontWeight: i == active ? FontWeight.w600 : null,
                      ),
                    ),
                  ],
                ),
              ),
            if (_slow) ...[
              const SizedBox(height: 14),
              Row(
                children: [
                  Icon(Icons.timer_outlined, size: 16, color: c.warning),
                  const SizedBox(width: 8),
                  Expanded(
                    child: Text(
                      l.t(I18nKeys.scan_processing_slow),
                      style: Theme.of(context).textTheme.bodySmall
                          ?.copyWith(color: c.warning),
                    ),
                  ),
                ],
              ),
            ],
            const SizedBox(height: 14),
            Wrap(
              spacing: 8,
              alignment: WrapAlignment.center,
              children: [
                TextButton(
                  onPressed: widget.onCancel,
                  child: Text(l.t(I18nKeys.ui_cancel)),
                ),
                TextButton(
                  onPressed: widget.onManual,
                  child: Text(l.t(I18nKeys.scan_action_manual)),
                ),
              ],
            ),
          ],
        ),
      ),
    );
  }
}

/// Manual entry: the last resort when recognition fails, and the fastest path
/// when the user already knows the expression. It validates with the same Core
/// parser, so a typo is caught before the field receives the text.
class _ManualEntry extends StatefulWidget {
  const _ManualEntry({
    required this.l10n,
    required this.initial,
    required this.onCancel,
    required this.onUse,
  });

  final L10n l10n;
  final String initial;
  final VoidCallback onCancel;
  final void Function(String text) onUse;

  @override
  State<_ManualEntry> createState() => _ManualEntryState();
}

class _ManualEntryState extends State<_ManualEntry> {
  late final TextEditingController _controller = TextEditingController(
    text: widget.initial,
  );
  Timer? _timer;
  String? _error;
  bool _validating = false;
  String? _validatedText;
  int _request = 0;

  @override
  void initState() {
    super.initState();
    if (widget.initial.trim().isNotEmpty) _check();
  }

  @override
  void dispose() {
    _timer?.cancel();
    _controller.dispose();
    super.dispose();
  }

  bool get _canUse {
    final text = _controller.text.trim();
    return text.isNotEmpty &&
        !_validating &&
        _error == null &&
        _validatedText == text;
  }

  void _check() {
    _timer?.cancel();
    final text = _controller.text.trim();
    final request = ++_request;
    if (text.isEmpty) {
      setState(() {
        _error = null;
        _validating = false;
        _validatedText = null;
      });
      return;
    }
    setState(() {
      _error = null;
      _validating = true;
      _validatedText = null;
    });
    _timer = Timer(const Duration(milliseconds: 400), () async {
      if (!mounted || request != _request) return;
      try {
        final result = await NativeEngine.instance.solveAsync({
          'mode': 'parse',
          'input': text,
          'x': 'x',
          'lang': 'en',
        });
        if (!mounted || request != _request) return;
        if (_controller.text.trim() != text) return;
        setState(() {
          _error = result.ok ? null : result.error;
          _validating = false;
          _validatedText = result.ok ? text : null;
        });
      } catch (_) {
        if (!mounted || request != _request) return;
        if (_controller.text.trim() != text) return;
        // A failed engine must not make manual entry unusable.
        setState(() {
          _error = null;
          _validating = false;
          _validatedText = text;
        });
      }
    });
  }

  void _submit() {
    if (!_canUse) return;
    widget.onUse(_controller.text.trim());
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Padding(
      padding: const EdgeInsets.fromLTRB(20, 20, 20, 16),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Text(
            widget.l10n.t(I18nKeys.scan_manual_title),
            style: Theme.of(context).textTheme.titleMedium,
          ),
          const SizedBox(height: 6),
          Text(
            widget.l10n.t(I18nKeys.scan_manual_hint),
            style: Theme.of(context).textTheme.bodySmall
                ?.copyWith(color: c.muted),
          ),
          const SizedBox(height: 16),
          Directionality(
            textDirection: TextDirection.ltr,
            child: TextField(
              controller: _controller,
              autofocus: true,
              textInputAction: TextInputAction.done,
              onChanged: (_) => _check(),
              onSubmitted: (_) => _submit(),
              style: const TextStyle(fontSize: OdeType.titleLarge),
              decoration: const InputDecoration(
                border: OutlineInputBorder(),
                isDense: true,
              ),
            ),
          ),
          const SizedBox(height: 8),
          if (_validating)
            Text(
              widget.l10n.t(I18nKeys.scan_stage_check),
              style: Theme.of(context).textTheme.bodySmall
                  ?.copyWith(color: c.muted),
            )
          else if (_error != null)
            Text(
              _error!,
              style: Theme.of(context).textTheme.bodySmall
                  ?.copyWith(color: c.warning),
            ),
          const Spacer(),
          Row(
            children: [
              Expanded(
                child: OutlinedButton(
                  onPressed: widget.onCancel,
                  child: Text(widget.l10n.t(I18nKeys.ui_cancel)),
                ),
              ),
              const SizedBox(width: 10),
              Expanded(
                flex: 2,
                child: FilledButton.icon(
                  onPressed: _canUse ? _submit : null,
                  icon: const Icon(Icons.check_rounded, size: 18),
                  label: Text(widget.l10n.t(I18nKeys.scan_action_use)),
                ),
              ),
            ],
          ),
        ],
      ),
    );
  }
}

class _FailedView extends StatelessWidget {
  const _FailedView({
    required this.l10n,
    required this.title,
    required this.message,
    required this.onRetry,
    required this.onCropAgain,
    required this.onManual,
    required this.showCropAgain,
  });

  final L10n l10n;
  final String title;
  final String message;
  final VoidCallback onRetry;
  final VoidCallback onCropAgain;
  final VoidCallback onManual;
  final bool showCropAgain;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Center(
      child: Padding(
        padding: const EdgeInsets.all(24),
        child: Column(
          mainAxisSize: MainAxisSize.min,
          children: [
            Icon(Icons.error_outline_rounded, size: 40, color: c.warning),
            const SizedBox(height: 12),
            Text(
              title,
              style: Theme.of(context).textTheme.titleMedium,
              textAlign: TextAlign.center,
            ),
            const SizedBox(height: 6),
            Text(
              message,
              style: Theme.of(context).textTheme.bodySmall
                  ?.copyWith(color: c.muted),
              textAlign: TextAlign.center,
            ),
            const SizedBox(height: 18),
            Wrap(
              spacing: 10,
              runSpacing: 8,
              alignment: WrapAlignment.center,
              children: [
                if (showCropAgain)
                  OutlinedButton(
                    onPressed: onCropAgain,
                    child: Text(l10n.t(I18nKeys.scan_action_crop_again)),
                  ),
                FilledButton(
                  onPressed: onRetry,
                  child: Text(l10n.t(I18nKeys.ui_back)),
                ),
                TextButton(
                  onPressed: onManual,
                  child: Text(l10n.t(I18nKeys.scan_action_manual)),
                ),
              ],
            ),
          ],
        ),
      ),
    );
  }
}
