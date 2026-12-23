import 'dart:ffi';
import 'dart:isolate';

import 'package:ffi/ffi.dart';

typedef _CoreCallNative = Pointer<Utf8> Function(
  Pointer<Utf8> request,
  Pointer<Void> token,
);
typedef _CoreCallDart = Pointer<Utf8> Function(
  Pointer<Utf8> request,
  Pointer<Void> token,
);
typedef _CoreFreeNative = Void Function(Pointer<Utf8> text);
typedef _CoreFreeDart = void Function(Pointer<Utf8> text);

/// Dedicated worker isolate entry point.  It opens `libodecore` once, serves
/// JSON requests serially, and frees every native response inside this
/// isolate so no native pointer ever crosses an isolate boundary.
Future<void> coreWorkerEntry(Map<String, dynamic> args) async {
  final mainPort = args['mainPort'] as SendPort;
  final libraryPath = args['libraryPath'] as String;
  final receive = ReceivePort();

  late final _CoreCallDart readCall;
  late final _CoreCallDart validateCall;
  late final _CoreFreeDart freeResult;
  try {
    final library = DynamicLibrary.open(libraryPath);
    readCall = library.lookupFunction<_CoreCallNative, _CoreCallDart>(
      'infinit_core_read_json',
    );
    validateCall = library.lookupFunction<_CoreCallNative, _CoreCallDart>(
      'infinit_core_validate_json',
    );
    freeResult = library.lookupFunction<_CoreFreeNative, _CoreFreeDart>(
      'infinit_free_result',
    );
  } catch (error) {
    mainPort.send({'type': 'spawn_error', 'error': '$error'});
    receive.close();
    return;
  }

  mainPort.send({'type': 'ready', 'port': receive.sendPort});

  receive.listen((message) {
    if (message is! Map) return;
    final type = message['type'];
    if (type == 'shutdown') {
      receive.close();
      return;
    }
    final id = message['id'] as int?;
    if (id == null) return;
    final symbol = message['symbol'] as String? ?? '';
    final request = message['request'] as String? ?? '';
    final tokenAddress = message['token'] as int? ?? 0;
    final tokenPtr = tokenAddress == 0
        ? nullptr
        : Pointer<Void>.fromAddress(tokenAddress);
    final requestPtr = request.toNativeUtf8();
    Pointer<Utf8> responsePtr = nullptr;
    try {
      final call = symbol == 'validate' ? validateCall : readCall;
      responsePtr = call(requestPtr, tokenPtr);
      if (responsePtr == nullptr) {
        mainPort.send({
          'type': 'result',
          'id': id,
          'ok': false,
          'error': 'native core bridge returned no response',
        });
        return;
      }
      final payload = responsePtr.toDartString();
      mainPort.send({
        'type': 'result',
        'id': id,
        'ok': true,
        'payload': payload,
      });
    } catch (error) {
      mainPort.send({
        'type': 'result',
        'id': id,
        'ok': false,
        'error': '$error',
      });
    } finally {
      if (responsePtr != nullptr) freeResult(responsePtr);
      calloc.free(requestPtr);
    }
  });
}
