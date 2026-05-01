# File Formats

FibmillR uses three JSON formats and one YOLO text format. This page documents all of them.

## Annotation JSON (the GUI's output)

Saved next to each MRC by the GUI's **Save Annotations** button (or generated as a template by `fibmillR init`).

```json
{
  "image_name": "atlas_001.mrc",
  "image_width": 4096,
  "image_height": 4096,
  "pixel_size_angstroms": 4.2,

  "grid_center": [2048, 2048],
  "grid_edge_radius": 1800,
  "millable_radius": 1500,
  "grid_rotation": 0.0,
  "grid_offset": [0, 0],
  "local_rotation": false,

  "squares": [
    {
      "id": 1,
      "bbox": [120, 340, 280, 500],
      "selected": true,
      "class": "good_square",
      "center": [200, 420]
    },
    {
      "id": 2,
      "bbox": [600, 700, 760, 860],
      "selected": false,
      "class": "bad_square",
      "center": [680, 780]
    }
  ]
}
```

### Field reference

| Field | Used by | Required | Notes |
|---|---|---|---|
| `image_name` | informational | no | Original MRC filename |
| `image_width`, `image_height` | informational | no | Atlas dimensions |
| `pixel_size_angstroms` | informational | no | Calibration |
| `grid_center` | training (if rotation ≠ 0), filter | yes if rotated | Atlas-pixel coordinates |
| `grid_edge_radius` | display only | no | Outer reference circle |
| `millable_radius` | filter | no | Used by `fibmillR filter` |
| `grid_rotation` | training | no | Degrees, applied to every bbox |
| `grid_offset` | training | no | `[x, y]` translation in pixels |
| `local_rotation` | training | no | If true, rotate each square around its own center instead of the grid center |
| `squares[].bbox` | training | yes | `[x1, y1, x2, y2]` axis-aligned, atlas-pixel coords |
| `squares[].selected` | training | yes | `true` → class 0 (good), `false` → class 1 (bad) |
| `squares[].class` | informational | no | Redundant with `selected` |
| `squares[].center` | informational | no | Redundant with bbox |

### How the model interprets it

`fibmillR prep` reads two fields per square: `bbox` (after applying `grid_rotation` + `grid_offset`) and `selected` (for class). Everything else is metadata for humans, the GUI, or post-filtering.

## Detection JSON (the model's output)

Written by `fibmillR predict`. One file per input atlas, named `<atlas-stem>_detections.json`.

```json
{
  "detections": [
    {
      "bbox": [120.5, 340.2, 280.7, 500.1],
      "class_id": 0,
      "class_name": "good_square",
      "confidence": 0.872,
      "center": [200.6, 420.15]
    }
  ],
  "total_count": 47,
  "good_square_count": 31,
  "bad_square_count": 16
}
```

| Field | Type | Notes |
|---|---|---|
| `detections` | array | One per detected square |
| `bbox` | `[x1,y1,x2,y2]` | Atlas-pixel coords (not tile-local) |
| `class_id` | int | 0 = good, 1 = bad |
| `class_name` | string | `good_square` or `bad_square` |
| `confidence` | float | Model score, 0–1 |
| `center` | `[cx, cy]` | Box center in atlas pixels |
| `total_count` | int | Length of `detections` |
| `good_square_count` | int | Convenience |
| `bad_square_count` | int | Convenience |

This is what `fibmillR filter` and `fibmillR export` consume.

## YOLO label files (training data on disk)

Produced by `fibmillR prep` under `<dataset>/train/labels/<tile>.txt` and `<dataset>/val/labels/<tile>.txt`. One line per box:

```
<class_id> <cx> <cy> <w> <h>
```

All values normalized to `[0, 1]` relative to the tile size. Example:

```
0 0.523438 0.412109 0.156250 0.156250
1 0.812500 0.234375 0.140625 0.156250
```

Written by `dataset.py:_save_yolo_labels`.

## `data.yaml`

Produced by `fibmillR prep`. Tells YOLO where to find images and what classes mean.

```yaml
path: /absolute/path/to/dataset
train: train/images
val: val/images
names:
  0: good_square
  1: bad_square
nc: 2
```

This is the file you pass to `fibmillR train --data-config`.

## CSV export

Produced by `fibmillR export --format csv`. Columns:

```
id,class,confidence,center_x,center_y,x1,y1,x2,y2
0,good_square,0.8721,200.60,420.15,120.50,340.20,280.70,500.10
```

Coordinates are atlas pixels.
