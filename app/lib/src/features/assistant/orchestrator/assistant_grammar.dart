/// GBNF grammars for the assistant's two-phase tool protocol.
///
/// Phase 1 (constrained) lets the model either call one of the two exact
/// math tools or emit `<answer>` to begin the unconstrained explanation.
/// Phase 2 runs with [toolOrAnswer] omitted so LaTeX and prose are free.
class AssistantGrammar {
  const AssistantGrammar._();

  /// Grammar used for the constrained decision step.
  static const toolOrAnswer = r'''
root        ::= tool-call | answer-start

answer-start ::= "<answer>"

tool-call   ::= "<tool_call>\n" (calc-call | core-call) "\n</tool_call>"

calc-call   ::= "{\"tool\":\"calc_eval\",\"args\":{\"expr\":" string ",\"action\":" string "}}"
core-call   ::= "{\"tool\":\"core_solve\",\"args\":{\"workbench\":" wb ",\"payload\":" object "}}"

wb          ::= "\"ode\"" | "\"calculus\"" | "\"linalg\"" | "\"geometry\"" | "\"discrete\"" | "\"stats\""

# Standard JSON primitives
object      ::= "{" ws ( pair ( "," ws pair )* )? "}" ws
pair        ::= string ":" ws value
array       ::= "[" ws ( value ( "," ws value )* )? "]" ws
value       ::= string | number | object | array | "true" | "false" | "null"
string      ::= "\"" ( [^"\\\x7F\x00-\x1F] | "\\" (["\\/bfnrt] | "u" [0-9a-fA-F]{4}) )* "\""
number      ::= ("-"? ([0-9] | [1-9] [0-9]*)) ("." [0-9]+)? ([eE] [-+]? [0-9]+)?
ws          ::= [ \t\n]*
''';
}
