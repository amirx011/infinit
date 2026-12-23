import 'dart:ffi';

/// A native cancellation token passed to the core bridge.  The native token
/// uses atomic reference counting in C++; the Dart handle owns one reference
/// and releases it explicitly or from [NativeFinalizer].
class CoreCancelToken {
  CoreCancelToken._({
    required Pointer<Void> pointer,
    required this._cancelNative,
    required this._isCancelledNative,
    required NativeFinalizer finalizer,
    required void Function(Pointer<Void>) releaseNative,
  }) : _handle = _NativeTokenHandle(pointer, releaseNative, finalizer);

  final _NativeTokenHandle _handle;
  final void Function(Pointer<Void>) _cancelNative;
  final bool Function(Pointer<Void>) _isCancelledNative;
  final List<void Function()> _listeners = [];
  bool _cancelled = false;

  /// Native address shared with the worker isolate.  Callers keep the token
  /// alive by holding this Dart object; the bridge additionally retains a
  /// native reference for every in-flight job.
  Pointer<Void> get nativePointer => _handle.pointer;

  bool get isCancelled =>
      _cancelled || (!_handle.released && _isCancelledNative(_handle.pointer));

  bool get isDisposed => _handle.released;

  void cancel() {
    if (_cancelled || _handle.released) return;
    _cancelled = true;
    _cancelNative(_handle.pointer);
    final snapshot = List<void Function()>.of(_listeners);
    for (final listener in snapshot) {
      listener();
    }
  }

  void addCancelListener(void Function() listener) {
    if (_cancelled || isCancelled) {
      listener();
      return;
    }
    _listeners.add(listener);
  }

  void removeCancelListener(void Function() listener) {
    _listeners.remove(listener);
  }

  /// Releases the Dart-owned native reference.  An in-flight C++ call or a
  /// bridge job still holds its own reference, so this is safe after cancel.
  void dispose() {
    _listeners.clear();
    _handle.release();
  }
}

class _NativeTokenHandle implements Finalizable {
  _NativeTokenHandle(this.pointer, this._releaseNative, this._finalizer) {
    _finalizer.attach(this, pointer, detach: this, externalSize: 16);
  }

  final Pointer<Void> pointer;
  final void Function(Pointer<Void>) _releaseNative;
  final NativeFinalizer _finalizer;
  bool released = false;

  void release() {
    if (released) return;
    released = true;
    _finalizer.detach(this);
    _releaseNative(pointer);
  }
}

/// Internal factory used by `CoreBridge` to build a token with the native ops
/// resolved from the loaded `libodecore` handle.
CoreCancelToken createCoreCancelToken({
  required Pointer<Void> pointer,
  required void Function(Pointer<Void>) retainNative,
  required void Function(Pointer<Void>) releaseNative,
  required void Function(Pointer<Void>) cancelNative,
  required bool Function(Pointer<Void>) isCancelledNative,
  required NativeFinalizer finalizer,
}) {
  return CoreCancelToken._(
    pointer: pointer,
    releaseNative: releaseNative,
    finalizer: finalizer,
    cancelNative: cancelNative,
    isCancelledNative: isCancelledNative,
  );
}
