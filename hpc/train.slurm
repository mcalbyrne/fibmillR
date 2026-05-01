#!/bin/bash
#SBATCH --job-name=fibmillr-train
#SBATCH --output=fibmillr-train-%j.out
#SBATCH --error=fibmillr-train-%j.err
#SBATCH --time=24:00:00
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=8
#SBATCH --mem=32G
#SBATCH --gres=gpu:1
#SBATCH --partition=gpu
#
# FibmillR Training Job Script
#
# Submit with: sbatch train.slurm
#
# Optional: Override defaults with environment variables:
#   DATASET_PATH=/path/to/dataset sbatch train.slurm
#

# ============================================================================
# CONFIGURATION
# ============================================================================

# Modules (adjust for your HPC)
PYTHON_MODULE="python/3.10"
CUDA_MODULE="cuda/11.8"

# Environment
VENV_DIR="${HOME}/envs/fibmillr"

# Training parameters (can be overridden via environment variables)
DATASET_PATH="${DATASET_PATH:-./dataset}"
OUTPUT_DIR="${OUTPUT_DIR:-./runs/train}"
EPOCHS="${EPOCHS:-100}"
BATCH_SIZE="${BATCH_SIZE:-16}"
IMAGE_SIZE="${IMAGE_SIZE:-1024}"
MODEL="${MODEL:-yolov8n.pt}"

# ============================================================================
# JOB EXECUTION
# ============================================================================

echo "=== FibmillR Training Job ==="
echo "Job ID: ${SLURM_JOB_ID}"
echo "Node: ${SLURM_NODELIST}"
echo "Start time: $(date)"
echo ""

# Load modules
module purge
module load ${PYTHON_MODULE}
module load ${CUDA_MODULE}

# Activate environment
source "${VENV_DIR}/bin/activate"

# Print GPU info
echo "=== GPU Information ==="
nvidia-smi
echo ""

# Print configuration
echo "=== Training Configuration ==="
echo "Dataset: ${DATASET_PATH}"
echo "Output: ${OUTPUT_DIR}"
echo "Epochs: ${EPOCHS}"
echo "Batch size: ${BATCH_SIZE}"
echo "Image size: ${IMAGE_SIZE}"
echo "Base model: ${MODEL}"
echo ""

# Verify CUDA availability
python -c "
import torch
print(f'PyTorch CUDA available: {torch.cuda.is_available()}')
print(f'GPU: {torch.cuda.get_device_name(0) if torch.cuda.is_available() else \"None\"}')
"
echo ""

# Run training
echo "=== Starting Training ==="
python -m fibmillR train \
    "${DATASET_PATH}" \
    --output "${OUTPUT_DIR}" \
    --epochs "${EPOCHS}" \
    --batch-size "${BATCH_SIZE}" \
    --img-size "${IMAGE_SIZE}" \
    --model "${MODEL}" \
    --device cuda

TRAIN_EXIT_CODE=$?

echo ""
echo "=== Training Complete ==="
echo "Exit code: ${TRAIN_EXIT_CODE}"
echo "End time: $(date)"

# Copy best model to a convenient location
if [ ${TRAIN_EXIT_CODE} -eq 0 ]; then
    BEST_MODEL=$(find "${OUTPUT_DIR}" -name "best.pt" -type f | head -1)
    if [ -n "${BEST_MODEL}" ]; then
        echo "Best model saved at: ${BEST_MODEL}"
    fi
fi

exit ${TRAIN_EXIT_CODE}
