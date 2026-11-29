# LaTeX -> project syntax converter

Corpus: 39 hand-written expressions plus 300 random trees. 15 were skipped because SymPy rewrote them onto a complex branch, leaving 324 considered. Each is printed with SymPy in two variants (explicit `\cdot`, folded fractions), converted by the core, parsed, and compared with the canonical form of the original.

**Pass rate: 324/324 = 100.0%** (target 98%).

No failures.

## Skipped

| input | latex | reason |
|---|---|---|
| `((cos(2) + cos(pi)))^(1/2)` | `\sqrt{-1 + \cos{\left(2 \right)}}` | SymPy rewrote the input (complex branch) |
| `sqrt(ln(sin(5)))` | `\sqrt{\log{\left(- \sin{\left(5 \right)} \right)} + i \cdot \pi}` | SymPy rewrote the input (complex branch) |
| `ln(ln(cos(2)))` | `\log{\left(\log{\left(- \cos{\left(2 \right)} \right)} + i \cdot \pi \right)}` | SymPy rewrote the input (complex branch) |
| `sqrt((sin(pi) - (5)/(1)))` | `\sqrt{5} \cdot i` | SymPy rewrote the input (complex branch) |
| `(((pi - 5) - (pi)/(pi)) - ln(sin(5)))` | `-6 - \log{\left(- \sin{\left(5 \right)} \right)} + \pi - i \cdot \pi` | SymPy rewrote the input (complex branch) |
| `ln((cos(pi)*sqrt(1)))` | `i \cdot \pi` | SymPy rewrote the input (complex branch) |
| `sqrt(cos(sqrt(3)))` | `\sqrt{\cos{\left(\sqrt{3} \right)}}` | SymPy rewrote the input (complex branch) |
| `ln(cos((7 + 1)))` | `\log{\left(- \cos{\left(8 \right)} \right)} + i \cdot \pi` | SymPy rewrote the input (complex branch) |
| `(sin(exp(5)))^(1/2)` | `\sqrt{\sin{\left(e^{5} \right)}}` | SymPy rewrote the input (complex branch) |
| `(sqrt(sqrt(pi))*ln(sin(5)))` | `\sqrt[4]{\pi} \cdot \left(\log{\left(- \sin{\left(5 \right)} \right)} + i \cdot \pi\right)` | SymPy rewrote the input (complex branch) |
| `ln(ln(sin(7)))` | `\log{\left(- \log{\left(\sin{\left(7 \right)} \right)} \right)} + i \cdot \pi` | SymPy rewrote the input (complex branch) |
| `(9 + sqrt(cos(pi)))` | `9 + i` | SymPy rewrote the input (complex branch) |
| `sqrt((sqrt(1)*(1 - pi)))` | `\sqrt{1 - \pi}` | SymPy rewrote the input (complex branch) |
| `(sin((7 + 5)))^(1/2)` | `\sqrt{\sin{\left(12 \right)}}` | SymPy rewrote the input (complex branch) |
| `sqrt(cos(exp(5)))` | `\sqrt{\cos{\left(e^{5} \right)}}` | SymPy rewrote the input (complex branch) |
