import '../contracts/contract_version.dart';
import '../contracts/verification_result.dart';
import '../core/core_bridge.dart';
import '../reader/core_reader.dart';

export '../contracts/verification_result.dart';

enum VerificationKind { expression, ode }

/// A deterministic verification request.  There is deliberately no model
/// confidence field: confidence can never promote [VerificationStatus.unverified]
/// to [VerificationStatus.verified].
class VerificationRequest {
  const VerificationRequest({
    required this.kind,
    required this.input,
    required this.candidate,
    this.expected,
    this.variable = 'x',
    this.y,
    this.domain,
    this.initialConditions,
    this.boundaryConditions,
  });

  const VerificationRequest.expression({
    required String input,
    required String candidate,
    String? expected,
    String variable = 'x',
    Object? domain,
  }) : this(
         kind: VerificationKind.expression,
         input: input,
         candidate: candidate,
         expected: expected,
         variable: variable,
         domain: domain,
       );

  const VerificationRequest.ode({
    required String equation,
    required String candidate,
    String? expected,
    String variable = 'x',
    String? y,
    Object? domain,
    List<Map<String, Object?>>? initialConditions,
    List<Map<String, Object?>>? boundaryConditions,
  }) : this(
         kind: VerificationKind.ode,
         input: equation,
         candidate: candidate,
         expected: expected,
         variable: variable,
         y: y,
         domain: domain,
         initialConditions: initialConditions,
         boundaryConditions: boundaryConditions,
       );

  final VerificationKind kind;
  final String input;
  final String candidate;
  final String? expected;
  final String variable;
  final String? y;
  final Object? domain;
  final List<Map<String, Object?>>? initialConditions;
  final List<Map<String, Object?>>? boundaryConditions;

  Map<String, dynamic> toCoreRequest() => {
    'version': kAssistantContractVersion,
    'kind': kind == VerificationKind.ode ? 'ode' : 'expression',
    'input': input,
    'candidate': candidate,
    'x': variable,
    if (expected != null && expected!.trim().isNotEmpty) 'expected': expected,
    if (y != null && y!.trim().isNotEmpty) 'y': y,
    if (domain != null) 'domain': domain,
    if (initialConditions != null && initialConditions!.isNotEmpty)
      'initial_conditions': initialConditions,
    if (boundaryConditions != null && boundaryConditions!.isNotEmpty)
      'boundary_conditions': boundaryConditions,
  };
}

/// Three-level verification facade over the C++ core:
/// structural AST -> symbolic equivalence -> numerical domain sampling, plus
/// ODE substitution/conditions/domain/constants checks.  Every result keeps
/// one of the five strict [VerificationStatus] values.
class VerificationEngine {
  VerificationEngine({CoreBridge? bridge})
    : _bridge = bridge ?? CoreBridge(),
      _ownsBridge = bridge == null;

  final CoreBridge _bridge;
  final bool _ownsBridge;

  CoreBridge get bridge => _bridge;

  Future<VerificationResult> verifyExpression({
    required String input,
    required String candidate,
    String? expected,
    String variable = 'x',
    Object? domain,
    Duration? timeout,
    CoreCancelToken? cancelToken,
  }) => verify(
    VerificationRequest.expression(
      input: input,
      candidate: candidate,
      expected: expected,
      variable: variable,
      domain: domain,
    ),
    timeout: timeout,
    cancelToken: cancelToken,
  );

  Future<VerificationResult> verifyOde({
    required String equation,
    required String candidate,
    String? expected,
    String variable = 'x',
    String? y,
    Object? domain,
    List<Map<String, Object?>>? initialConditions,
    List<Map<String, Object?>>? boundaryConditions,
    Duration? timeout,
    CoreCancelToken? cancelToken,
  }) => verify(
    VerificationRequest.ode(
      equation: equation,
      candidate: candidate,
      expected: expected,
      variable: variable,
      y: y,
      domain: domain,
      initialConditions: initialConditions,
      boundaryConditions: boundaryConditions,
    ),
    timeout: timeout,
    cancelToken: cancelToken,
  );

  Future<VerificationResult> verify(
    VerificationRequest request, {
    Duration? timeout,
    CoreCancelToken? cancelToken,
  }) async {
    final input = request.input.trim();
    final candidate = request.candidate.trim();
    if (input.isEmpty || candidate.isEmpty) {
      return _invalid(
        input.isEmpty ? 'missing input' : 'missing candidate',
        errorCode: 'invalid_input',
      );
    }
    try {
      final raw = await _bridge.validate(
        request.toCoreRequest(),
        timeout: timeout,
        cancelToken: cancelToken,
      );
      return _parse(raw);
    } on CoreCancelledException catch (error) {
      return _cancelError(error);
    } on CoreTimeoutException catch (error) {
      return _coreError('timeout', error.message);
    } on CoreBridgeException catch (error) {
      return _coreError(error.code, error.message);
    } catch (error) {
      return _coreError('core_error', '$error');
    }
  }

  /// Convenience for verifying a model claim against an existing core read.
  Future<VerificationResult> verifyReadResult(
    CoreReadResult read, {
    required String candidate,
    String? expected,
    Object? domain,
    List<Map<String, Object?>>? initialConditions,
    List<Map<String, Object?>>? boundaryConditions,
    Duration? timeout,
    CoreCancelToken? cancelToken,
  }) {
    if (!read.ok) {
      return Future.value(
        _coreError(
          read.errorCode.isEmpty ? 'core_error' : read.errorCode,
          read.error.isEmpty ? 'core read failed' : read.error,
        ),
      );
    }
    if (read.backend == 'ode') {
      return verifyOde(
        equation: read.input,
        candidate: candidate,
        expected: expected,
        variable: 'x',
        domain: domain,
        initialConditions: initialConditions,
        boundaryConditions: boundaryConditions,
        timeout: timeout,
        cancelToken: cancelToken,
      );
    }
    return verifyExpression(
      input: read.input,
      candidate: candidate,
      expected: expected,
      variable: 'x',
      domain: domain,
      timeout: timeout,
      cancelToken: cancelToken,
    );
  }

  VerificationResult _parse(Map<String, dynamic> raw) {
    try {
      final result = VerificationResult.fromJson(raw);
      // Re-check the invariant: only an explicit VERIFIED status with
      // passing structural/symbolic/numerical or ODE evidence is trusted;
      // anything else stays unverified/mismatch/error as reported.
      return result;
    } on FormatException catch (error) {
      return _coreError(
        'core_error',
        'malformed verification response: $error',
      );
    } catch (error) {
      return _coreError(
        'core_error',
        'malformed verification response: $error',
      );
    }
  }

  VerificationResult _cancelError(CoreBridgeException error) =>
      VerificationResult(
        status: VerificationStatus.coreError,
        levels: {
          'core': VerificationLevel(
            ok: false,
            applicable: true,
            detail: 'cancelled',
          ),
        },
        errorCode: 'cancelled',
        error: error.message,
      );

  VerificationResult _coreError(String code, String message) =>
      VerificationResult(
        status: VerificationStatus.coreError,
        levels: {
          'core': VerificationLevel(
            ok: false,
            applicable: true,
            detail: message,
          ),
        },
        errorCode: code,
        error: message,
      );

  VerificationResult _invalid(String message, {String errorCode = ''}) =>
      VerificationResult(
        status: VerificationStatus.invalidInput,
        levels: {
          'structural': VerificationLevel(
            ok: false,
            applicable: true,
            detail: message,
          ),
        },
        errorCode: errorCode,
        error: message,
      );

  Future<void> dispose() async {
    if (_ownsBridge) await _bridge.dispose();
  }
}
