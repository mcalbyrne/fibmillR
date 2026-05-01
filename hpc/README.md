# FibmillR HPC Deployment

Scripts for running FibmillR on HPC clusters with GPU support.

## Quick Start

### 1. Copy to HPC

Transfer the project to your HPC system:

```bash
# From your local machine
rsync -avz /path/to/fibmillR user@hpc.cluster.edu:~/projects/
```

### 2. Set Up Environment

SSH to your HPC and run the setup script:

```bash
cd ~/projects/fibmillR/hpc

# Edit setup_env.sh first to match your HPC's module names
# (check available modules with: module avail python; module avail cuda)
nano setup_env.sh

# Run setup
bash setup_env.sh
```

### 3. Prepare Dataset

```bash
# Load environment
module load python/3.10 cuda/11.8
source ~/envs/fibmillr/bin/activate

# Prepare training data (CPU is fine for this step)
python -m fibmillR prep /path/to/mrc/files --output ./dataset
```

### 4. Submit Training Job

```bash
# Edit train.slurm to set your dataset path, or use environment variables
DATASET_PATH=./dataset EPOCHS=100 sbatch train.slurm

# Monitor job
squeue -u $USER
tail -f fibmillr-train-*.out
```

### 5. Run Predictions

```bash
# After training completes
MODEL_PATH=./runs/train/weights/best.pt \
INPUT_PATH=/path/to/atlas/images \
sbatch predict.slurm
```

## Configuration

### Module Names

Edit the module names in the scripts to match your HPC. Common variations:

| HPC System | Python Module | CUDA Module |
|------------|---------------|-------------|
| Generic    | `python/3.10` | `cuda/11.8` |
| Some HPCs  | `python3/3.10.4` | `cudatoolkit/11.8` |
| Conda-based| `anaconda3/2023.09` | `cuda/11.8` |

Run `module avail` to see what's available on your system.

### GPU Partitions

The scripts use `--partition=gpu`. Change this to match your HPC:
- `gpu` (common)
- `gpu-a100`, `gpu-v100` (specific GPU types)
- `gpuq`, `gpu_queue` (variations)

Check available partitions with: `sinfo` or `squeue -p gpu`

### Resource Allocation

Default allocations in `train.slurm`:
- **Time**: 24 hours
- **Memory**: 32 GB
- **CPUs**: 8 cores
- **GPUs**: 1

Adjust based on your needs:
```bash
#SBATCH --time=48:00:00     # 48 hours for longer training
#SBATCH --mem=64G           # More memory for larger batches
#SBATCH --gres=gpu:2        # Multiple GPUs (if supported)
```

## Files

| File | Description |
|------|-------------|
| `setup_env.sh` | One-time environment setup |
| `train.slurm` | SLURM job script for model training |
| `predict.slurm` | SLURM job script for inference |
| `requirements-gpu.txt` | Dependencies (PyTorch installed separately) |

## Troubleshooting

### "Module not found"
Check available modules: `module avail python` and update script accordingly.

### "CUDA out of memory"
Reduce batch size: `BATCH_SIZE=8 sbatch train.slurm`

### "No GPU available"
- Check partition has GPUs: `sinfo -p gpu`
- Verify CUDA module loaded: `nvcc --version`
- Check PyTorch sees GPU: `python -c "import torch; print(torch.cuda.is_available())"`

### Job stuck in queue
- Check queue status: `squeue -p gpu`
- Try different partition or time limit
- Some HPCs have separate queues for short/long jobs
