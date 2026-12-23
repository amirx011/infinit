import '../contracts/contract_version.dart';
import '../core/core_bridge.dart';
import 'core_reader_models.dart';
import 'core_result_normalizer.dart';

export 'core_reader_models.dart';
export 'core_result_normalizer.dart';

/// Typed reader in front of [CoreBridge].  It runs the C++ core on a worker
/// isolate and normalizes the returned trace without touching core
/// mathematics or inventing results.
class CoreReader {
  CoreReader({CoreBridge? bridge})
    : _bridge = bridge ?? CoreBridge(),
      _ownsBridge = bridge == null;

  final CoreBridge _bridge;
  final bool _ownsBridge;

  CoreBridge get bridge => _bridge;

  Future<CoreReadResult> read(
    Map<String, dynamic> request, {
    Duration? timeout,
    CoreCancelToken? cancelToken,
  }) async {
    final envelope = await _bridge.read(
      request,
      timeout: timeout,
      cancelToken: cancelToken,
    );
    return CoreResultNormalizer.normalize(envelope);
  }

  Future<CoreReadResult> readExpression(
    String expression, {
    String action = 'auto',
    String mode = 'strict_exact',
    String variable = 'x',
    Map<String, dynamic>? environment,
    Map<String, dynamic>? extra,
    Duration? timeout,
    CoreCancelToken? cancelToken,
  }) {
    final request = <String, dynamic>{
      'version': kAssistantContractVersion,
      'backend': 'calc',
      'expression': expression,
      'action': action,
      'mode': mode,
      'x': variable,
      ...?extra,
    };
    if (environment != null) request['env'] = environment;
    return read(request, timeout: timeout, cancelToken: cancelToken);
  }

  Future<CoreReadResult> readOde(
    String input, {
    String mode = 'ode',
    String variable = 'x',
    int? maxAstDepth,
    int? maxAstNodes,
    Map<String, dynamic>? extra,
    Duration? timeout,
    CoreCancelToken? cancelToken,
  }) {
    final request = <String, dynamic>{
      'version': kAssistantContractVersion,
      'backend': 'ode',
      'mode': mode,
      'input': input,
      'x': variable,
      ...?extra,
    };
    if (maxAstDepth != null) request['max_ast_depth'] = maxAstDepth;
    if (maxAstNodes != null) request['max_ast_nodes'] = maxAstNodes;
    return read(request, timeout: timeout, cancelToken: cancelToken);
  }

  Future<void> dispose() async {
    if (_ownsBridge) await _bridge.dispose();
  }
}
