# Annotating Atlases

This is where you teach the model. You'll open MRC atlas images in the GUI, lay down a grid of squares, mark which ones are good milling targets, and save. The result is a JSON file next to each MRC.

## What you need

- One or more cryo-FIB/SEM **atlas images** in `.mrc` format (typically 4K–8K pixels per side)
- The **GUI** built and launched (see [Installation](installation.html))

A handful of well-annotated atlases (5–10) is enough to start. More is always better, but quality beats quantity.

## Opening an atlas

1. Launch the GUI: `./build/dist/FibmillR_Launcher.sh`
2. Choose an **input directory** containing your `.mrc` files. The file list on the left populates with everything it finds.
3. Click an atlas to load it into the viewer.

The MRC reader normalizes contrast using the 1st and 99th percentile of pixel values, so even very low-contrast atlases should be visible.

## Placing squares

There are two ways to get grid squares onto the atlas.

### Option A — Grid Finder (recommended)

If your atlas has a regular grid, the **Grid Finder** can extrapolate the whole pattern from two reference squares.

1. Click **Grid Finder** to enter template mode.
2. Drag two adjacent grid squares onto two real grid cells in the atlas.
3. Adjust their size and rotation using the handles.
4. Click **Apply Grid** to fill the whole atlas with squares matching the template.

### Option B — Detect with a model

If you've already trained a model (or have one to bootstrap from):

1. Click **Detect with Model**, choose your `.pt` weights file.
2. Boxes are populated automatically from the model's predictions.
3. You can then click squares to correct any mistakes before saving.

## Marking good vs bad

Once squares are placed:

- **Click a square** to toggle it. **Green = good** (selected, milling target). **Red = bad** (not selected).
- You only need to click the **good** ones. Anything left red counts as a "bad_square" example.
- Squares outside the **millable zone** (green circle) are dimmed and won't be useful targets — leave them as bad.

> **Why mark the bad ones at all?** The model needs negative examples to learn the difference. If you only labeled good squares, it would never learn what *not* to flag.

## Adjusting the millable zone

The green circle marks the **millable radius** — the area of the grid the FIB column can reach. Drag its edge to resize. The center spinboxes set its position. Squares whose centers fall outside this circle are dimmed and excluded by `fibmillR filter` later.

This circle is **not** used during training — it's purely a post-processing aid.

## Rotation and offset

If the grid is tilted or shifted relative to your template placement, use the **Grid Rotation** and **Grid Offset** spinboxes to correct it. As of the current version, these transforms are applied to the saved bbox coordinates at training time, so what you see is what the model gets.

## Saving

Click **Save Annotations**. The GUI writes `<atlas>.json` next to the `.mrc` file. The JSON contains the image dimensions, grid center, millable radius, rotation/offset, and a list of squares with their bboxes and `selected: true|false` flags.

Switching to a different atlas in the file list **auto-saves** your current annotations first.

## After you've annotated several atlases

Once you have a folder of `.mrc` + `.json` pairs, head to **[Training](training.html)** to turn them into a model.

## Quick checklist

- [ ] All MRC files have a matching `.json` next to them
- [ ] Each annotated atlas has at least a few **green** (good) and **red** (bad) squares
- [ ] The millable zone circle is positioned where you want it (only matters for filtering, not training)
- [ ] You've saved (or switched atlases — that auto-saves)
