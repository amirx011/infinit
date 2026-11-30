# 1,000 solves: resident memory

- RSS after warm-up: 124020 KiB
- Peak RSS during the loop: 125552 KiB
- Peak growth from warm-up: 1532 KiB
- Growth after the first 100 calls: 12 KiB
- Samples (every 100 calls): 125540, 125544, 125548, 125548, 125548, 125548, 125548, 125548, 125548, 125552

The first sample absorbs lazy initialisation inside the solver, so the
steady figure is the leak signal: a per-request leak of 4 KiB would add
about 3,600 KiB over the remaining 900 calls. The loop mixes ODE,
integral, derivative, Wronskian, direction field, a topic and a rejected
equation.
