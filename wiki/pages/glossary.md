# Glossary

A short reference for the cryo-EM and machine-learning terms FibmillR throws around.

## Cryo-EM and FIB-SEM

**Atlas image** — A low-magnification overview of an entire cryo-EM grid, typically a 4K–8K pixel composite. FibmillR works on atlases, not on high-magnification micrographs.

**Cryo-EM** — Cryogenic electron microscopy. Imaging biological samples at liquid-nitrogen temperatures.

**FIB / FIB-SEM** — Focused Ion Beam (with a Scanning Electron Microscope). Used to thin frozen samples to electron-transparent thicknesses (lamellae) before imaging.

**Grid** — The physical mesh that holds the cryo-EM sample. Typically a circular grid 3 mm across, divided into a regular pattern of **grid squares** by the mesh.

**Grid square** — A single square cell of the grid, typically 50–200 µm on a side. The unit of decision in FIB milling: each square is either a good target or not.

**Lamella** — A thin slice of a cell or tissue produced by FIB milling, suitable for high-resolution cryo-ET or cryo-EM imaging.

**Millable area / millable zone** — The region of the grid the FIB column can physically reach. Usually a circle around the grid center; squares outside it cannot be milled regardless of how good they look.

**Milling target** — A grid square selected for FIB milling. The "good_square" class in FibmillR.

**MRC** — A binary file format used throughout cryo-EM for image stacks and volumes. Atlases are typically saved as 2D MRC images.

## Machine learning

**bbox** — Bounding box. Four numbers `[x1, y1, x2, y2]` describing an axis-aligned rectangle around an object.

**class_id** — Integer label for object category. In FibmillR: 0 = good_square, 1 = bad_square.

**Confidence threshold** — Minimum model score required to keep a detection. Higher = fewer detections, more confident.

**CUDA** — NVIDIA's GPU compute platform. PyTorch's `device='cuda'` uses it.

**Detection** — A model's prediction of a single object: class, bounding box, confidence score.

**Epoch** — One pass through the entire training dataset. Models typically need dozens to hundreds.

**Fine-tuning** — Continuing training from a pretrained model rather than starting from random weights. FibmillR fine-tunes YOLOv8.

**IoU (Intersection over Union)** — Overlap metric for bounding boxes: area of intersection divided by area of union. Used both for evaluation (mAP at IoU 0.5) and for NMS (deduplicating detections).

**Label** — The ground-truth annotation a model is trained to reproduce.

**Learning rate** — How big a step the optimizer takes per batch. Too high → unstable; too low → painfully slow.

**mAP / mAP50** — Mean Average Precision. The standard detection-quality metric. `mAP50` measures it at IoU threshold 0.5 (lenient); `mAP50-95` averages over thresholds 0.5 to 0.95 (strict).

**MPS** — Apple's Metal Performance Shaders. PyTorch's `device='mps'` uses Apple Silicon GPUs.

**NMS (Non-Maximum Suppression)** — Removes duplicate detections of the same object: keep the highest-confidence box, drop overlapping ones above an IoU threshold. FibmillR runs NMS both per-tile (handled by Ultralytics) and across tiles (custom code in `engine.py`).

**Patience** — Number of epochs without validation improvement before training stops early.

**Tile / tiling** — Splitting a large image into smaller, model-sized pieces. Atlases are 4K–8K pixels but the model trains and runs on 1024-pixel tiles. Detections are merged back to atlas coordinates afterwards.

**Train/val split** — Dividing your annotated data into training data (the model learns from this) and validation data (held out to measure generalization). FibmillR splits whole atlases, not individual tiles, to prevent leakage.

**Validation** — Evaluating the model on data it didn't train on, after each epoch. Drives early stopping and tells you if the model is overfitting.

**YOLO** — "You Only Look Once" — a family of single-stage object detectors known for speed.

**YOLOv8** — The version FibmillR uses (via the `ultralytics` Python package). Variants: `n` (nano, fastest), `s`, `m`, `l`, `x` (largest, slowest).

## FibmillR-specific

**Annotation JSON** — The file the GUI saves, one per atlas, listing every grid square and whether it's selected (good) or not.

**Detection JSON** — The file the model outputs, one per atlas, listing every detected square with its class and confidence.

**Grid Finder** — A GUI feature that extrapolates the full grid pattern from two manually-placed reference squares.

**Local rotation** — When `local_rotation: true` in the JSON, each square rotates around its own center rather than around the grid center. Used by the GUI's grid-finder template mode.

**`prep`** — The CLI step that turns annotated atlases into a YOLO-format training dataset.
