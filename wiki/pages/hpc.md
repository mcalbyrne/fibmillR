# Running on HPC

Training on your laptop is fine for proof-of-concept, but real training runs (large atlases, many epochs, larger backbones) want a GPU cluster. FibmillR ships with two SLURM job scripts: `hpc/train.slurm` and `hpc/predict.slurm`.

## One-time setup

On a login node:

```bash
git clone https://github.com/mcalbyrne/fibmillR.git
cd fibmillR
bash hpc/setup_env.sh
```

`setup_env.sh` creates a virtualenv at `~/envs/fibmillr` with the GPU dependencies (`requirements-gpu.txt`) and installs FibmillR in editable mode.

You may need to adjust the module names at the top of the SLURM scripts (`PYTHON_MODULE`, `CUDA_MODULE`) to match your cluster.

## Submitting a training job

```bash
sbatch hpc/train.slurm
```

Defaults:

- 24-hour time limit
- 1 GPU, 8 CPUs, 32 GB RAM
- Reads dataset from `./dataset`, writes outputs to `./runs/train`

Override with environment variables:

```bash
DATASET_PATH=/scratch/me/dataset \
OUTPUT_DIR=/scratch/me/runs \
EPOCHS=200 \
BATCH_SIZE=32 \
sbatch hpc/train.slurm
```

The job logs go to `fibmillr-train-<JOBID>.out` and `.err` in the directory you submitted from. Watch the output:

```bash
tail -f fibmillr-train-*.out
```

When the job finishes, you'll see the path to `best.pt` printed at the bottom.

## Submitting an inference job

```bash
INPUT_DIR=/scratch/me/new_atlases \
MODEL=/scratch/me/runs/train/weights/best.pt \
OUTPUT_DIR=/scratch/me/predictions \
sbatch hpc/predict.slurm
```

Inference is fast — typical wall time is minutes per atlas, not hours.

## Heads up: train.slurm flags are stale

At the time of writing, `hpc/train.slurm` uses the older positional+flag form of the CLI (`python -m fibmillR train DATASET --output ... --img-size ... --model ...`). The current CLI uses `--data-config`, `--output-dir`, `--image-size`, `--base-model`. **The script will fail as-is** — either fix the flags in `train.slurm` or replace the python invocation with:

```bash
fibmillR train \
    --data-config "${DATASET_PATH}/data.yaml" \
    --output-dir "${OUTPUT_DIR}" \
    --epochs "${EPOCHS}" \
    --batch-size "${BATCH_SIZE}" \
    --image-size "${IMAGE_SIZE}" \
    --base-model "${MODEL}" \
    --device cuda
```

This will be fixed in a forthcoming commit.

## Using your own scheduler

The SLURM scripts are simple wrappers — load modules, activate env, call the CLI. If you're on PBS, LSF, or a Kubernetes-based scheduler, copy the body of `train.slurm` into your scheduler's job format. The key requirement is `--gres=gpu:1` (or your scheduler's equivalent) and a CUDA-capable Python environment.

## Tips

- **Use the cluster filesystem for datasets.** Tile counts run into the thousands; reading from a fast scratch filesystem matters.
- **Check `nvidia-smi`.** The job script prints it at startup so you can confirm you got the GPU you expected.
- **Monitor `results.csv`.** During training, peek at `<output-dir>/train/results.csv` to see loss and mAP per epoch without waiting for the run to end.
