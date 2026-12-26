# Calculator kernel source map

`core/calc_kernel/src/` mirrors the core's mathematical domains, with the
kernel runtime kept separate. Include internal headers from the
`calc_kernel/src` root using their full domain path (or as the kernel C++
public headers in `calc_kernel/include/`).

```
kernel/                 registry, plugin interfaces, IR, JSON, C ABI, workbench bridge runtime
algebra/
  equations/            exact equation/inequality solving (solveset, radicals, transcendental)
  poly_algebra.cpp      polynomial algebra plugin helpers
calculus/               limits (Gruntz), derivatives, integration, series, calculus plugin
trigonometry/           trigonometric rewrite plugin
discrete_mathematics/   number theory plugin
probability_statistics/
  discrete_probability/ discrete probability distributions and conditional probability plugin
workbenches/            bridge from the core workbenches into kernel plugins
                        (workbench_bridge.cpp dispatch + matrix_exact.cpp, system_solver.cpp,
                        advanced_linalg_bridge.cpp, shared hidden declarations in internal.hpp)
```

Every `.cpp` is compiled once through `calc_kernel_objs` in
`core/calc_kernel/CMakeLists.txt` and linked into `calc_kernel`, `odecore` and
`odecore_shared`.
