# CLI Reference

All commands take `-v` / `--verbose` for debug-level logging. Run `fibmillR <command> --help` for live help.

## `fibmillR init`

Create empty annotation JSON templates next to MRC files.

```bash
fibmillR init --input <mrc-or-dir>
```

| Flag | Required | Default | Description |
|---|---|---|---|
| `--input`, `-i` | yes | — | An `.mrc` file or a directory of them |
| `--output`, `-o` | no | `<input>.json` | Override output path (single-file mode only) |

## `fibmillR prep`

Tile annotated atlases into a YOLO-format training dataset.

```bash
fibmillR prep --input-dir <annotated-dir> --output-dir <dataset-dir>
```

| Flag | Required | Default | Description |
|---|---|---|---|
| `--input-dir`, `-i` | yes | — | Directory of `.mrc` + `.json` pairs |
| `--output-dir`, `-o` | yes | — | Where to write the YOLO dataset |
| `--tile-size` | no | 1024 | Tile side length in pixels |
| `--overlap` | no | 0.2 | Overlap fraction between tiles |
| `--val-split` | no | 0.2 | Fraction of atlases held out for validation |
| `--min-area` | no | 100 | Minimum bbox area in pixels² |
| `--min-visibility` | no | 0.3 | Minimum bbox visibility after tile clipping |

## `fibmillR train`

Fine-tune a YOLOv8 detection model on a prepared dataset.

```bash
fibmillR train --data-config <data.yaml> --output-dir <runs-dir>
```

| Flag | Required | Default | Description |
|---|---|---|---|
| `--data-config`, `-d` | yes | — | Path to `data.yaml` produced by `prep` |
| `--output-dir`, `-o` | yes | — | Where to write training outputs |
| `--base-model` | no | `yolov8n.pt` | Pretrained backbone |
| `--epochs` | no | 100 | Maximum training epochs |
| `--batch-size` | no | 16 | Per-step batch size |
| `--image-size` | no | 1024 | Model input size; should match `--tile-size` |
| `--device` | no | auto | `cpu`, `cuda`, `mps` |
| `--freeze` | no | 0 | Number of backbone layers to freeze |
| `--lr0` | no | 0.01 | Initial learning rate |
| `--lrf` | no | 0.01 | Final LR factor (end LR ≈ `lr0 * lrf`) |
| `--patience` | no | 50 | Early-stopping patience in epochs |

Output: `<output-dir>/train/weights/best.pt`.

## `fibmillR predict`

Run inference on one atlas or a folder of them.

```bash
fibmillR predict --model <best.pt> --input <mrc-or-dir> --output-dir <out>
```

| Flag | Required | Default | Description |
|---|---|---|---|
| `--model`, `-m` | yes | — | Trained `.pt` weights file |
| `--input`, `-i` | yes | — | An `.mrc` file or directory of `.mrc`/`.png`/`.tif` |
| `--output-dir`, `-o` | yes | — | Where to write detection JSONs |
| `--conf` | no | 0.25 | Minimum confidence to keep a detection |
| `--iou` | no | 0.45 | NMS IoU threshold |
| `--tile-size` | no | 1024 | Tile size for inference; `0` disables tiling |
| `--overlap` | no | 0.2 | Tile overlap |
| `--device` | no | auto | `cpu`, `cuda`, `mps` |
| `--create-annotations` | no | false | Also write a GUI-compatible annotation JSON |

## `fibmillR filter`

Drop detections whose centers fall outside a circle.

```bash
fibmillR filter --input <det.json> --output <filtered.json> \
                --center-x <px> --center-y <px> --radius <px>
```

| Flag | Required | Default | Description |
|---|---|---|---|
| `--input`, `-i` | yes | — | Input detection JSON |
| `--output`, `-o` | yes | — | Output JSON |
| `--center-x` | yes | — | Circle center X (atlas pixels) |
| `--center-y` | yes | — | Circle center Y (atlas pixels) |
| `--radius` | yes | — | Circle radius (atlas pixels) |

## `fibmillR export`

Export a detection JSON to CSV (or filtered JSON).

```bash
fibmillR export --input <det.json> --output <out.csv> [--format csv|json]
```

| Flag | Required | Default | Description |
|---|---|---|---|
| `--input`, `-i` | yes | — | Input detection JSON |
| `--output`, `-o` | yes | — | Output file |
| `--format`, `-f` | no | `csv` | `csv` or `json` |
| `--include-bad` | no | false | Include `bad_square` rows in the output |

## Global flags

- `--version` — print version and exit
- `-v` / `--verbose` — enable debug logging (works with every subcommand)
