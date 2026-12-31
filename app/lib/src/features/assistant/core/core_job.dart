import 'dart:async';
import 'dart:isolate';

import 'core_cancel_token.dart';

class CoreJob {
  CoreJob({
    required this.id,
    required this.symbol,
    required this.requestJson,
    required this.token,
    required this.ownsToken,
    required this.completer,
  });

  final int id;
  final String symbol;
  final String requestJson;
  final CoreCancelToken token;
  final bool ownsToken;
  final Completer<Map<String, dynamic>> completer;
  Timer? timer;
  void Function()? cancelListener;
  CoreWorker? worker;
  bool dispatched = false;
  bool finished = false;
  bool resourcesReleased = false;
  bool tokenJobRefReleased = false;
  bool tokenWrapperDisposed = false;
}

class CoreWorker {
  CoreWorker(this.receivePort);

  final ReceivePort receivePort;
  final Completer<void> exited = Completer<void>();
  Isolate? isolate;
  SendPort? sendPort;
  bool ready = false;
  bool alive = true;
  bool stopping = false;
  bool shutdownSent = false;
  CoreJob? current;

  void markExited() {
    if (!exited.isCompleted) exited.complete();
  }
}
