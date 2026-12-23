import 'dart:ffi';

import 'core_exceptions.dart';

typedef _CreateTokenNative = Pointer<Void> Function();
typedef _CreateTokenDart = Pointer<Void> Function();
typedef _TokenPtrNative = Void Function(Pointer<Void> token);
typedef _TokenPtrDart = void Function(Pointer<Void> token);
typedef _IsCancelledNative = Int32 Function(Pointer<Void> token);
typedef _IsCancelledDart = int Function(Pointer<Void> token);

/// Native cancel-token operations resolved from `libodecore`.
class CoreNativeTokenApi {
  CoreNativeTokenApi(DynamicLibrary library) {
    try {
      _create = library.lookupFunction<_CreateTokenNative, _CreateTokenDart>(
        'infinit_cancel_token_create',
      );
      _retain = library.lookupFunction<_TokenPtrNative, _TokenPtrDart>(
        'infinit_cancel_token_retain',
      );
      _release = library.lookupFunction<_TokenPtrNative, _TokenPtrDart>(
        'infinit_cancel_token_release',
      );
      _cancel = library.lookupFunction<_TokenPtrNative, _TokenPtrDart>(
        'infinit_cancel_token_cancel',
      );
      _isCancelled = library
          .lookupFunction<_IsCancelledNative, _IsCancelledDart>(
            'infinit_cancel_token_is_cancelled',
          );
      finalizer = NativeFinalizer(
        library.lookup<NativeFinalizerFunction>('infinit_cancel_token_release'),
      );
    } catch (error) {
      throw CoreBridgeUnavailable(
        'libodecore is missing the assistant bridge symbols: $error',
      );
    }
  }

  late final _CreateTokenDart _create;
  late final _TokenPtrDart _retain;
  late final _TokenPtrDart _release;
  late final _TokenPtrDart _cancel;
  late final _IsCancelledDart _isCancelled;
  late final NativeFinalizer finalizer;

  Pointer<Void> create() => _create();
  void retain(Pointer<Void> pointer) => _retain(pointer);
  void release(Pointer<Void> pointer) => _release(pointer);
  void cancel(Pointer<Void> pointer) => _cancel(pointer);
  bool isCancelled(Pointer<Void> pointer) => _isCancelled(pointer) != 0;
}
