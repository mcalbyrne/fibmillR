# Welcome to FibmillR

FibmillR helps you find **good FIB-milling targets** in cryo-EM atlas overview images. You annotate a handful of atlases (marking which grid squares are good and which are bad), train a YOLOv8 detection model on those examples, then point the model at new atlases to flag the millable squares automatically.

## What you get

- A **GUI** (Qt6) for opening MRC atlases, laying down grid squares, and marking good/bad
- A **command-line tool** (`fibmillR`) for everything else: dataset prep, training, prediction, filtering, export
- **SLURM scripts** for running training and inference on a GPU cluster

## The five-step workflow

1. **Annotate** — open atlases in the GUI, mark good and bad squares, save
2. **Prep** — turn the annotations into a YOLO-format training dataset
3. **Train** — fine-tune YOLOv8 on your annotated examples
4. **Predict** — run the trained model on new atlases
5. **Filter & export** — restrict to the millable zone and write a CSV of targets

Each of these has its own page in this wiki.

## Where to go next

- New here? Start with **[Installation](installation.html)** then **[Annotating](annotating.html)**.
- Already installed? Jump to **[Annotating](annotating.html)**.
- Just want to know the commands? See the **[CLI reference](cli-reference.html)**.
- On a cluster? See **[HPC](hpc.html)**.
- Something not working? See **[Troubleshooting](troubleshooting.html)**.
- Unfamiliar term? See the **[Glossary](glossary.html)**.

## What the model actually learns

It's a **two-class object detector**:

- Class 0 = `good_square` — the squares you marked as milling targets (`selected: true` in the saved JSON)
- Class 1 = `bad_square` — every other square you placed

So you only need to *click on the good ones* in the GUI — the rest are labeled "bad" automatically.

At inference, you can keep just `class_id == 0` if you only care about the good targets.
