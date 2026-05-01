# Training a Model

Training has two stages: **prep** (turn your annotations into a YOLO dataset on disk) and **train** (fine-tune YOLOv8 on it).

## Stage 1 — Prep

```bash
fibmillR prep \
    --input-dir /path/to/annotated/ \
    --output-dir /path/to/dataset/
```

The input directory should contain pairs of `<name>.mrc` + `<name>.json`. Anything without a matching JSON is skipped with a warning.

### What prep does

For each annotated atlas, it:

1. Reads the MRC and normalizes contrast (1%–99% percentile).
2. Slides a 1024×1024 window across the image with 20% overlap, saving each tile as a JPEG.
3. For every grid square in the JSON, computes which tiles it overlaps and writes a YOLO-format label file (`class_id cx cy w h`, all normalized to [0,1]).
4. Splits **whole atlases** into train/val (default 80/20) — never tiles from the same atlas, so the val set is genuinely held out.
5. Writes a `data.yaml` pointing at the train/val image directories.

### Useful prep flags

| Flag | Default | What it does |
|---|---|---|
| `--tile-size` | 1024 | Tile side length in pixels |
| `--overlap` | 0.2 | Overlap between adjacent tiles (0.2 = 20%) |
| `--val-split` | 0.2 | Fraction of atlases held out for validation |
| `--min-area` | 100 | Drop boxes smaller than this many pixels² |
| `--min-visibility` | 0.3 | Drop boxes that are <30% visible after tile clipping |

> **If your squares are very small** (under ~200 px), tighten `--min-visibility` (e.g. `0.5`) to keep edge-clipped tiles from producing partial labels — or shrink `--tile-size` so squares more often fit fully inside one tile.

## Stage 2 — Train

```bash
fibmillR train \
    --data-config /path/to/dataset/data.yaml \
    --output-dir /path/to/runs/ \
    --epochs 100
```

That's the minimum. Most of the time you don't need anything else.

### What happens

- A YOLOv8 nano model (`yolov8n.pt`) is fine-tuned on your dataset.
- The device is auto-picked: NVIDIA CUDA → Apple MPS → CPU. Override with `--device cpu` if you want to force it.
- Training writes everything under `<output-dir>/train/`: weights (`best.pt`, `last.pt`), loss curves (`results.png`, `results.csv`), confusion matrix, label distributions.
- Early stopping kicks in if validation mAP doesn't improve for `--patience` epochs (default 50).

When training finishes, you'll see:

```
Best model saved to: /path/to/runs/train/weights/best.pt
```

That's the file you'll pass to `fibmillR predict`.

### Useful train flags

| Flag | Default | What it does |
|---|---|---|
| `--base-model` | `yolov8n.pt` | Pretrained backbone. Try `yolov8s.pt`/`yolov8m.pt` for more capacity |
| `--epochs` | 100 | Maximum training epochs (early-stops earlier if no improvement) |
| `--batch-size` | 16 | Per-step batch. Reduce if you run out of GPU memory |
| `--image-size` | 1024 | Should match `--tile-size` from prep |
| `--device` | auto | `cpu`, `cuda`, or `mps` |
| `--freeze` | 0 | Freeze the first N backbone layers (try 10 if you have very little data) |
| `--lr0` | 0.01 | Initial learning rate |
| `--patience` | 50 | Epochs without improvement before stopping |

### Sanity checks during training

Look at `<output-dir>/train/results.png` after the run. The two curves you care about:

- **`box_loss`** — bounding-box regression loss; should drop steadily.
- **`metrics/mAP50`** — mean average precision at 0.5 IoU; should rise and plateau.

If `mAP50` stays near zero, something is wrong with your labels. The most common cause: very few annotated examples, or a `--tile-size` / `--image-size` mismatch.

### How long does it take

Roughly:

- **Apple Silicon MPS** — a 100-epoch run on ~5–10 atlases (100–500 tiles) takes 30–90 minutes.
- **NVIDIA RTX (24GB)** — 5–15 minutes for the same.
- **CPU** — ⊥. Use it only for tiny tests.

## After training

You have a `best.pt`. Head to **[Predicting](predicting.html)**.
