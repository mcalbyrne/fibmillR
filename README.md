# FibmillR

Atlas Image Analysis for Identifying Millable Areas in Cryo-FIB/SEM

## Overview

FibmillR is a deep learning tool that detects grid squares in cryo-EM atlas images and classifies each one as a good or bad FIB-milling target. It uses YOLOv8 (two-class detection) trained on operator-labeled atlases.

## Features

- **Annotation templates**: Generate JSON annotation files from MRC atlases
- **Dataset preparation**: Tile large atlases into YOLO-format training data
- **Model training**: Fine-tune YOLOv8 detection models
- **Tiled inference**: Run prediction on full atlases with cross-tile NMS
- **Filter & export**: Restrict detections to a millable zone and export to CSV/JSON
- **GUI**: Qt6 interface for interactive annotation and visualization

## Classes

- `good_square` (class 0) — selected milling targets
- `bad_square` (class 1) — squares to avoid

## Installation

```bash
git clone https://github.com/yourusername/fibmillR.git
cd fibmillR
pip install -e .
```

## Quick Start

### 1. Create annotation templates

```bash
fibmillR init --input /path/to/atlas_images/
```

This produces a `<atlas>.json` next to each MRC, with empty `squares: []` and the image dimensions, grid center guess, and millable radius pre-filled.

### 2. Annotate squares

Open each JSON (or use the GUI) and add entries to `squares`. Set `selected: true` for good milling targets, `false` otherwise:

```json
{
  "image_name": "atlas_001.mrc",
  "image_width": 4096,
  "image_height": 4096,
  "grid_center": [2048, 2048],
  "millable_radius": 1500,
  "squares": [
    {"id": 1, "bbox": [120, 340, 280, 500], "selected": true},
    {"id": 2, "bbox": [600, 700, 760, 860], "selected": false}
  ]
}
```

### 3. Prepare the training dataset

```bash
fibmillR prep --input-dir /path/to/annotated/ --output-dir /path/to/dataset/
```

Tiles atlases (default 1024 px, 0.2 overlap) and writes a YOLO-format dataset with a `data.yaml`.

### 4. Train

```bash
fibmillR train --data-config /path/to/dataset/data.yaml \
               --output-dir /path/to/training/ \
               --base-model yolov8n.pt \
               --epochs 100
```

Device is auto-detected (cuda → mps → cpu); override with `--device`.

### 5. Predict

```bash
fibmillR predict --model /path/to/training/train/weights/best.pt \
                 --input /path/to/new_atlas.mrc \
                 --output-dir /path/to/results/
```

Pass a directory to `--input` for batch inference. Tiled inference is automatic for atlases larger than `--tile-size` (default 1024).

### 6. Filter and export

```bash
fibmillR filter --input results/atlas_detections.json \
                --output results/atlas_milled.json \
                --center-x 2048 --center-y 2048 --radius 1500

fibmillR export --input results/atlas_milled.json \
                --output results/atlas_targets.csv \
                --format csv
```

## HPC

SLURM templates for cluster training and prediction live in `hpc/`:

- `hpc/setup_env.sh` — environment setup
- `hpc/train.slurm` — training job
- `hpc/predict.slurm` — inference job

## Building the GUI

```bash
mkdir build && cd build
cmake ..
make
./dist/FibmillR_Launcher.sh
```

## License

MIT License
