# Troubleshooting

## "fibmillR: command not found"

Activate the virtual environment that has FibmillR installed, or re-install:

```bash
pip install -e .
which fibmillR
```

If you used the GUI's bundled environment, the `fibmillR` CLI is at `build/dist/fibmillr_env/bin/fibmillR`. The launcher script activates this for you, but if you're running from the terminal you need to activate it yourself:

```bash
source build/dist/fibmillr_env/bin/activate
```

## Training is very slow

- Run `python -c "import torch; print(torch.cuda.is_available(), torch.backends.mps.is_available())"`. If both are `False`, you're training on CPU.
- On Apple Silicon, force MPS with `--device mps`. Some Ultralytics versions don't auto-pick MPS reliably.
- Try `--batch-size 8` if you're running out of GPU memory (you'll see "CUDA out of memory" or MPS allocation failures).
- Shrink `--image-size` (and `--tile-size` at prep time) to 640 — the model becomes 2.5× faster but loses detail.

## "MPS backend is not available"

You're on macOS but using a Python build without MPS support. Install Python 3.10+ from python.org or via Homebrew, then re-create your venv. Anaconda Pythons sometimes ship without MPS.

## Model finds nothing on new atlases

- **Confidence threshold is too high.** Try `--conf 0.1` to see if anything was filtered out.
- **The model didn't train enough.** Check `<output-dir>/train/results.png` — if `mAP50` is below ~0.3, train longer or with more data.
- **Tile size mismatch.** If `prep` used `--tile-size 1024` but `predict` is using `--tile-size 640`, results degrade. Match them.
- **Atlas contrast.** Check that `read_mrc` + `normalize_atlas` actually produces a visible image — open the `.mrc` in the GUI and see if the atlas looks reasonable. Very low-contrast atlases can normalize to all-zeros if the 1st–99th percentile range collapses.

## Model finds far too many false positives

- Raise `--conf` (try 0.5).
- More importantly, add more **bad_square** examples to your training set. The most common cause of false positives is a class imbalance where the model has plenty of "good" examples but few "bad" ones to learn from.

## "No annotations found for atlas_X.mrc, skipping"

`fibmillR prep` couldn't find a `.json` next to the MRC. Either:

- You haven't annotated this atlas yet (open it in the GUI and save).
- The JSON is in a different directory than the MRC.
- The filename stems don't match (`atlas_001.mrc` needs `atlas_001.json`, not `atlas_001_annotations.json`).

## GUI crashes on launch

- Check that Qt6 is installed: `qmake --version` or `qmake6 --version`.
- Re-run `cmake ..` from a clean build directory: `rm -rf build && mkdir build && cd build && cmake .. && make`.
- On Linux, missing fonts or display libraries can cause startup crashes. Try `QT_DEBUG_PLUGINS=1 ./build/dist/FibmillR_Launcher.sh` to see what's missing.

## "Failed to read MRC file"

The file may be corrupted or in an unusual format. FibmillR uses `mrcfile.open(..., permissive=True)`, so most variants work, but:

- 3D stacks: only the first slice is used (you'll see a warning).
- Compressed MRC: not supported. Decompress first.
- 32-bit float vs int16: both are supported.

## Validation mAP is high but the model still misses real squares

- Your val split might contain easier atlases than the ones you're testing on. Try `--val-split 0.3` and re-run `prep`.
- The val/train split is **not seeded** — you'll get a different split every time you run `prep`. If you want reproducibility, re-prep until you get a representative val set, or modify `dataset.py:132` to seed the shuffle.

## Annotation JSON saved but the model trains on the wrong positions

If you used **grid rotation or offset** in the GUI, those transforms are now applied at training time. If you're seeing misaligned labels:

- Check the version: this fix is in `_extract_boxes_from_annotations` in `fibmillR/dataset.py`. If your code predates this fix, either pull latest or set `grid_rotation: 0` and `grid_offset: [0, 0]` in your annotation JSONs.
- Run `fibmillR prep -v` and check the debug output for "Applying grid transform: ...". If you see it, the transform *is* being applied.

## Build fails: "Qt6Core not found"

```bash
# macOS
brew install qt
export CMAKE_PREFIX_PATH=$(brew --prefix qt)/lib/cmake

# Ubuntu
sudo apt install qt6-base-dev qt6-tools-dev
```

Then re-run `cmake ..`.

## Anything else

Run with `-v` to get debug logging:

```bash
fibmillR prep -v -i ... -o ...
fibmillR train -v -d ... -o ...
fibmillR predict -v -m ... -i ... -o ...
```

If the issue persists, file a bug at <https://github.com/mcalbyrne/fibmillR/issues> with the verbose output, your platform, and a minimal example.
