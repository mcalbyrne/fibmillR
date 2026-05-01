# Filtering and Exporting

After prediction you have a JSON of detections covering the entire atlas. Usually you only care about squares **inside the millable zone**, and you want them as a **CSV** for downstream tools.

## Filter to the millable zone

The model doesn't know about your microscope's millable radius — it just finds squares wherever they are. Use `fibmillR filter` to drop anything outside the reachable area:

```bash
fibmillR filter \
    --input results/atlas_detections.json \
    --output results/atlas_milled.json \
    --center-x 2048 --center-y 2048 \
    --radius 1500
```

Coordinates are in **atlas pixels**. The center and radius typically come from your annotation JSON or from the GUI's millable-zone circle.

The output JSON has the same shape as the input but contains only detections whose **center** falls inside the circle.

## Export to CSV

```bash
fibmillR export \
    --input results/atlas_milled.json \
    --output results/atlas_targets.csv \
    --format csv
```

CSV columns:

| Column | Meaning |
|---|---|
| `id` | Sequential index in this file |
| `class` | `good_square` or `bad_square` |
| `confidence` | Model score, 0–1 |
| `center_x`, `center_y` | Box center in atlas pixels |
| `x1`, `y1`, `x2`, `y2` | Box corners in atlas pixels |

By default, only `good_square` detections are exported. Add `--include-bad` if you want both classes.

You can also export filtered JSON instead of CSV with `--format json` — useful if you only want to drop the bad squares:

```bash
fibmillR export -i milled.json -o milled_good_only.json -f json
```

## Putting it all together

A complete one-liner from raw prediction to a clean target list:

```bash
fibmillR predict --model best.pt --input new_atlas.mrc --output-dir out/  && \
fibmillR filter  --input out/new_atlas_detections.json \
                 --output out/new_atlas_milled.json \
                 --center-x 2048 --center-y 2048 --radius 1500  && \
fibmillR export  --input out/new_atlas_milled.json \
                 --output out/new_atlas_targets.csv -f csv
```

You'll end up with `new_atlas_targets.csv` containing the centers and bounding boxes of every good milling target the model is confident about, restricted to the area your microscope can actually reach.

## Tips

- **Keep the unfiltered JSON.** `fibmillR filter` doesn't modify the original — keep it around in case you want to redo the filtering with a different radius.
- **`compute_grid_center`.** If you're scripting and don't already know the grid center, the Python API has `fibmillR.io.compute_grid_center(detections)` which estimates it from the bounding box of all detections (most reliable) or via least-squares circle fit.
