# Conversion benchmarks

Run from the repository root.

```sh
uv run --locked python -m benchmarks.run --triangles 100000 --repeat 5 --json build/baseline.json
```

For several sizes in one report, use `--triangles 10000 100000 1000000`.

## What runs

Each size produces 16 combinations.

| Variable | Options |
| --- | --- |
| Mesh | Grid with shared vertices or independent triangles |
| Conversion | STL to OBJ, OBJ to STL, binary to ASCII STL, ASCII to binary STL |
| API | `file` includes file reads and writes. `bytes` starts with the input in memory. |

Each case gets one untimed warmup. Every repeat runs in a fresh process.
Only the conversion call is timed. The runner then checks the triangle
count and the vertices of the first, middle and last triangles.

## Reading the JSON

Compare matching rows on the same machine with the same repeat count.

| Field | What it measures |
| --- | --- |
| `elapsed_ns` | Median time per conversion, in nanoseconds |
| `triangles_per_second` | Triangle count divided by the median time in seconds |
| `peak_rss_bytes` | Highest process memory use across timed runs, including Python and buffers. `null` if unavailable |
