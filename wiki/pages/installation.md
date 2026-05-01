# Installation

FibmillR has two installable pieces: the **Python package** (CLI + libraries) and the **Qt6 GUI**. The CLI is enough to train and predict; the GUI is for annotation.

## Prerequisites

- **Python 3.10 or newer**
- **Qt6** (only if you want the GUI). On macOS: `brew install qt`. On Ubuntu: `sudo apt install qt6-base-dev`.
- **CMake 3.16+** (only for the GUI build)
- A GPU is *not required* but speeds up training enormously. NVIDIA CUDA, Apple Silicon MPS, and CPU are all supported and auto-detected.

## 1. Get the code

```bash
git clone https://github.com/mcalbyrne/fibmillR.git
cd fibmillR
```

## 2. Install the Python package

```bash
pip install -e .
```

This installs the `fibmillR` command into your current environment along with its dependencies (`ultralytics`, `torch`, `mrcfile`, `numpy`, `Pillow`, `opencv-python`, `tqdm`).

> **Tip.** Use a virtual environment to keep things tidy:
> ```bash
> python -m venv .venv
> source .venv/bin/activate
> pip install -e .
> ```

Verify:

```bash
fibmillR --version
```

## 3. Build the GUI (optional)

```bash
mkdir build
cd build
cmake ..
make
```

The build creates a self-contained Python virtualenv inside `build/dist/fibmillr_env/` and a launcher script that activates it before opening the app. After the build succeeds:

```bash
./dist/FibmillR_Launcher.sh
```

On macOS this opens the app bundle (`FibmillR-GUI.app`). On Linux it launches the binary directly.

> **Note.** Re-running `make` after pulling new code will rebuild only what changed. If you change `gui/src/*.cpp` or `*.h`, run `make` again before relaunching.

## 4. (Optional) HPC cluster

If you want to train on a GPU cluster, see the **[HPC](hpc.html)** page. You can use the same Python install, just on the cluster's filesystem.

## Verifying the install

A quick smoke test:

```bash
# Make sure the CLI is on PATH
fibmillR --help

# Confirm Torch sees your GPU (or MPS, or just CPU)
python -c "import torch; print('CUDA:', torch.cuda.is_available(), 'MPS:', torch.backends.mps.is_available())"
```

If `fibmillR --help` prints the list of subcommands and the Torch line shows your accelerator, you're good.
