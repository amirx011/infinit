# Expression syntax

## 1. General rules

- Input is an equation or an expression.
- Whitespace is optional.
- Common Unicode characters are normalised: `−` → `-`, `×` → `*`, `÷` → `/`, `π` → `pi`.
- Variable names are not limited to Latin letters, but `x`, `y` and `c` are recommended for consistency.

## 2. Equations and derivatives

| Syntax | Meaning |
|---|---|
| `y' = y` | first derivative |
| `y'' + y = 0` | second derivative |
| `y''' - y = 0` | third derivative |
| `dy/dx = y` | first derivative |
| `y = x*y' + (y')^2` | Clairaut equation |
| `(2x+y) + (x+2y)*y' = 0` | explicit form |
| `(x+y)dx + (x+2y)dy = 0` | differential form |

The right-hand side is optional; `y' = 0` is equivalent to `y'` without `= 0`.

> A prime is valid only after a variable name. `y'` and `y''` become `Deriv(y, x, n)`.

## 3. Operators

| Operator | Example | Description |
|---|---|---|
| `+` `-` | `x - 2` | addition and subtraction |
| `*` | `2*x` | explicit multiplication |
| implicit multiplication | `2x`, `3(x+1)`, `(x+1)(x-1)`, `2xy`, `2XY` | between a number/parenthesis and a variable/parenthesis; short letter runs also multiply (`2xy` → `2*x*y`, `2XY` → `2*X*Y`). Function names (`exp`, `atan`, ...), constants (`pi`, `e`) and differentials (`dx`, `dy`) are not split. |
| `/` | `x/y` | division |
| `^` or `**` | `x^2`, `x**(1/2)` | power |
| `()` `[]` `{}` | `(x+1)` | grouping |
| `|...|` | `|x|` | absolute value |

Power is right-associative: `2^3^2 = 2^(3^2) = 512`.

## 4. Numbers

- Integers: `42`, `-7`
- Decimals: `0.25` → exact fraction `1/4`
- Fractions: `1/3` (as division of two integers)
- Integers outside `int64` return an overflow error.

No automatic conversion to `double` is performed.

## 5. Functions

| Group | Functions |
|---|---|
| Trigonometric | `sin`, `cos`, `tan`, `cot`, `sec`, `csc` |
| Inverse trigonometric | `asin`, `acos`, `atan` |
| Hyperbolic | `sinh`, `cosh`, `tanh`, `asinh`, `acosh`, `atanh` |
| Exponential/logarithmic | `exp`, `ln`, `log` (both natural logarithm) |
| Other | `sqrt`, `abs` |

Examples:

```
sin(x)
exp(-x)
ln(abs(y))
sqrt(x^2 + 1)
```

`e` and `pi` are known as symbolic constants.

## 6. Answer conventions

| Form | Display |
|---|---|
| Explicit | `y = f(x)` |
| Implicit | `u(x,y) = C` |
| Parametric | `x(p) = ...`, `y(p) = ...` |
| Singular | Separate list |
| Quadrature | Contains `∫ f(x) dx` and flag `closed_form=false` |

`C` is the first constant, `C2` the second, and so on.

## 7. Sample inputs

<!-- doc-test: samples -->

```
y' = x/y
y' = (x^2+y^2)/(x*y)
y' = y
y' + y/x = x^2
y' = y^2
y' = 1 + y^2
y' = x*y + y^2
y' = (x+y)^2
y = x*y' + (y')^2
y = 2*x*y' + (y')^2
(2x+y) + (x+2y)*y' = 0
(x+y)dx + (x+2y)dy = 0
2*y + x*y' = 0
y'' - 3y' + 2y = 0
y'' + y = 0
y'' = 6x
y'' - y = 0
```

## 8. Parser limits

- Expression depth is at most 200.
- Function names are lowercased (`SIN(x)` = `sin(x)`).
- Implicit multiplication between two short variable names (`xy`) is supported (`xy` → `x*y`), as in `2xy` and `2XY`; function names (`exp`, `atan`, ...), constants (`pi`, `e`) and differentials (`dx`, `dy`) are not split.
- `log` is always natural logarithm; write logarithms in other bases as `ln(x)/ln(b)`.
- `|...|` means absolute value only; use it carefully in nested expressions.
