# Rupa WASM DOM benchmark

Run the app from this directory:

```sh
../../../bin/rupa go dev
```

Open `http://127.0.0.1:8082`, then create and rerender 10,000 rows. The
template renderer time uses the browser's monotonic `performance.now()` clock
and excludes model generation and clearing the previous list. This is a
non-keyed full-render baseline; the template's `key` attribute is emitted as
metadata but is not yet connected to `dom.keyedApply`.

The Firefox browser harness reports synchronous click duration and elapsed
time to the next animation frame:

```sh
../../../tests/browser/run_benchmark.pl
```

These are measurements of one headless-browser run, not a stable 60 FPS
acceptance benchmark. The harness verifies behavior but intentionally has no
machine-dependent timing threshold.
