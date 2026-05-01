# FibmillR Wiki

User-facing documentation. Source markdown lives in `pages/`. The HTML site is generated into `html/`.

## Read the wiki

Open `html/index.html` in a browser — it redirects to `home.html` and the sidebar takes you everywhere from there.

```bash
open wiki/html/index.html         # macOS
xdg-open wiki/html/index.html     # Linux
```

Or serve it locally:

```bash
python wiki/build_wiki.py --serve
# → http://localhost:8000
```

## Edit the wiki

1. Edit a `.md` file under `wiki/pages/`.
2. Rebuild:
   ```bash
   python wiki/build_wiki.py
   ```
3. Refresh your browser.

To add a new page, drop a `<slug>.md` into `pages/` and add `("<slug>", "Sidebar Title")` to the `PAGES` list at the top of `build_wiki.py`.

The build script uses only the Python stdlib — no `pip install` needed.

## What's covered

- **Home** — what FibmillR does, the five-step workflow
- **Installation** — Python package + GUI build
- **Annotating Atlases** — using the Qt6 GUI
- **Training a Model** — `prep` + `train`
- **Running Predictions** — `predict`, tiled inference, active-learning loop
- **Filter & Export** — millable-zone filter, CSV export
- **HPC** — SLURM job scripts
- **CLI Reference** — every flag for every subcommand
- **File Formats** — annotation JSON, detection JSON, YOLO labels, `data.yaml`
- **Troubleshooting** — common errors and fixes
- **Glossary** — cryo-EM and ML terms used throughout
