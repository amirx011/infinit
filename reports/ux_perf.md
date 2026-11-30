# UI performance

Measured by `app/tool/ux_perf_test.dart` with `flutter test`
(debug build, JIT, no GPU raster thread). These numbers say
whether the widget tree is expensive to build and whether the
engine blocks the interface; they are not release-frame stats.

| Item | Value |
| --- | --- |
| Host | 13th Gen Intel(R) Core(TM) i7-13620H |
| Dart | 3.14.0 (stable) (Wed Nov 4 16:28:39 2026 -0800) on "linux_x64" |
| Flutter | Flutter 3.50.0 |
| Native engine version | 1.0.0 |
| First frame, cold process (engine load included) | 876.3 ms |
| Next launch, engine already loaded | 213.0 ms |
| Solve, Ctrl+Enter to rendered answer | 310.4 ms |
| Scroll frame, mean build + layout | 4.41 ms |
| Scroll frame, p95 | 7.23 ms |
| Scroll frame, worst | 8.72 ms |
| Frames over the 16 ms budget | 0 / 40 |

## What the numbers mean

The engine runs in an isolate, so a solve never blocks the frame loop: the interface keeps pumping while it works and the status bar offers Cancel throughout. The cost measured above is the wait for the answer, not frozen time. The solve is started with the documented Ctrl+Enter shortcut.

A frame in this run only pays build and layout; a release build also paints and rasterises on the GPU, which this harness cannot measure. The debug JIT is the pessimist here, so a release frame is not slower than these numbers unless the scene is fill-rate bound.
