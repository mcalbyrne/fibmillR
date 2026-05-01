# Running Predictions

Once you have a trained model (`best.pt`), use `fibmillR predict` to find grid squares in new atlases.

## Single atlas

```bash
fibmillR predict \
    --model /path/to/runs/train/weights/best.pt \
    --input /path/to/new_atlas.mrc \
    --output-dir /path/to/results/
```

This writes `results/new_atlas_detections.json` containing every detected square along with its class (`good_square` or `bad_square`), confidence, bounding box, and center point.

The console output tells you how many of each class were found:

```
Found 47 grid squares:
  Good squares (milling targets): 31
  Bad squares: 16
```

## A whole folder

Pass a directory to `--input` and FibmillR processes every MRC inside it:

```bash
fibmillR predict \
    --model best.pt \
    --input /path/to/atlas_dir/ \
    --output-dir /path/to/results/
```

One detection JSON per atlas lands in the output directory.

## How tiled inference works

Atlases are typically much larger than what the model was trained on (4K–8K pixels vs 1024-pixel tiles). FibmillR handles this for you:

- The atlas is split into overlapping tiles (default 1024 px, 20% overlap).
- Each tile is run through the model.
- Detections from all tiles are merged into the original atlas's coordinate system.
- **Cross-tile NMS** removes duplicate detections of the same square that appeared in multiple overlapping tiles.

You can tweak this with `--tile-size` and `--overlap`. Set `--tile-size 0` to disable tiling and run the whole atlas through the model in one shot (only sensible if your atlas is small or your GPU is very large).

## Threshold knobs

| Flag | Default | What it does |
|---|---|---|
| `--conf` | 0.25 | Minimum confidence to keep a detection. Raise it (e.g. 0.5) for fewer, more confident detections |
| `--iou` | 0.45 | IoU threshold for non-maximum suppression. Lower = stricter dedup |
| `--device` | auto | `cpu`, `cuda`, `mps` |

If you're getting too many false positives, raise `--conf`. If you're missing real squares, lower it.

## Round-tripping detections back into the GUI

Sometimes you want to *review* the model's predictions before using them — for example, on a new atlas you're about to add to your training set. Use `--create-annotations`:

```bash
fibmillR predict \
    --model best.pt \
    --input new_atlas.mrc \
    --output-dir results/ \
    --create-annotations
```

This writes both the standard detection JSON and a GUI-compatible **annotation JSON** next to the atlas. Open the atlas in the GUI and the detected squares appear pre-loaded, ready for you to correct and re-save.

This is the core of the **active learning loop**:

1. Train on your existing atlases.
2. Predict on a new atlas with `--create-annotations`.
3. Open in the GUI, fix any mistakes, save.
4. Re-prep and re-train — your dataset just grew with minimal effort.

## What's in the output JSON

Each detection looks like:

```json
{
  "bbox": [x1, y1, x2, y2],
  "class_id": 0,
  "class_name": "good_square",
  "confidence": 0.87,
  "center": [cx, cy]
}
```

All coordinates are in the original atlas pixel space (not tile-local). See **[File formats](file-formats.html)** for the full schema.

## Next steps

- Restrict to the millable zone and export a CSV: **[Filter & export](filter-export.html)**.
- Or feed the result back into the GUI for refinement (see "round-tripping" above).
