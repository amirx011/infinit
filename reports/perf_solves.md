# Solve timings on the fixed corpora

- Cases: 107 (10 returned an explicit failure)
- Median of three runs per case, after one warm-up call
- Total for one run of every case: 256 ms
- Slowest case: 17.7 ms

| # | ms | mode | input / case |
|---|---|---|---|
| 1 | 17.7 | ode | `(x*y - 1)dx + (x^2 - x*y)dy = 0` |
| 2 | 10.9 | ode | `y dx + (x^2*y - x)dy = 0` |
| 3 | 10.5 | taylor | `taylor_ln` |
| 4 | 9.4 | ode | `y''' - y = 0` |
| 5 | 8.9 | ode | `y' = y^2 - 2/x^2` |
| 6 | 8.6 | topic | `fourier_x2_exp` |
| 7 | 8.6 | ode | `y' = y^2 - y/x + 1/x^2` |
| 8 | 8.1 | ode | `y' = 1/(x+y)` |
| 9 | 7.3 | ode | `(y*exp(x*y)+2*x)dx + (x*exp(x*y)+3*y^2)dy = 0` |
| 10 | 7.3 | optimize | `optimize_extra_symbol` |
| 11 | 7.0 | ode | `y' = (x+y)^2` |
| 12 | 6.2 | topic | `fourier_x2` |
| 13 | 5.8 | ode | `(y*cos(x*y)+2*x)dx + (x*cos(x*y)+1)dy = 0` |
| 14 | 5.4 | ode | `2*y'*cos(x) = 2*cos(x)^2 - y*sin(x) + y^2` |
| 15 | 5.3 | topic | `fourier_x` |
| 16 | 5.2 | ode | `x*y*y' - y^2 + x^2*e^(y/x) = 0` |
| 17 | 4.8 | ode | `y' + y*tan(x) = y^3*cos(x)` |
| 18 | 4.6 | optimize | `optimize_unbounded_csc` |
| 19 | 4.2 | ode | `y' - 3*y = x^4` |
| 20 | 4.2 | ode | `y = x*(y')^2 + (y')^3` |

Host: Linux x86_64, release `libodecore`; this is a debug-free C++ build but the Python ctypes bridge adds call overhead to every row.

The app never solves on the UI thread: `native_engine.dart` wraps every call in `Isolate.run`. The slowest corpus case (17.5 ms) and the 310 ms debug-build solve measured in `reports/ux_perf.md` therefore cannot stall a frame; the phase 8 scroll trace stayed at 4.2 ms mean.
