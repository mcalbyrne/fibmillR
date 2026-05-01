#!/bin/bash
#SBATCH --job-name=fibmillr-predict
#SBATCH --output=fibmillr-predict-%j.out
#SBATCH --error=fibmillr-predict-%j.err
#SBATCH --time=04:00:00
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=4
#SBATCH --mem=16G
#SBATCH --gres=gpu:1
#SBATCH --partition=gpu
#
# FibmillR Prediction/Inference Job Script
#
# Submit with: sbatch predict.slurm
#
# Override defaults:
#   INPUT_PATH=/path/to/images MODEL_PATH=/path/to/best.pt sbatch predict.slurm
#

# ============================================================================
# CONFIGURATION
# ============================================================================

# Modules (adjust for your HPC)
PYTHON_MODULE="python/3.10"
CUDA_MODULE="cuda/11.8"

# Environment
VENV_DIR="${HOME}/envs/fibmillr"

# Prediction parameters
INPUT_PATH="${INPUT_PATH:-./data}"
MODEL_PATH="${MODEL_PATH:-./best.pt}"
OUTPUT_DIR="${OUTPUT_DIR:-./predictions}"
CONFIDENCE="${CONFIDENCE:-0.5}"
TILE_SIZE="${TILE_SIZE:-1024}"

# ============================================================================
# JOB EXECUTION
# ============================================================================

echo "=== FibmillR Prediction Job ==="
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
echo "=== Prediction Configuration ==="
echo "Input: ${INPUT_PATH}"
echo "Model: ${MODEL_PATH}"
echo "Output: ${OUTPUT_DIR}"
echo "Confidence threshold: ${CONFIDENCE}"
echo "Tile size: ${TILE_SIZE}"
echo ""

# Create output directory
mkdir -p "${OUTPUT_DIR}"

# Run prediction
echo "=== Starting Prediction ==="
python -m fibmillR predict \
    "${INPUT_PATH}" \
    --model "${MODEL_PATH}" \
    --output "${OUTPUT_DIR}" \
    --confidence "${CONFIDENCE}" \
    --tile-size "${TILE_SIZE}" \
    --device cuda

PREDICT_EXIT_CODE=$?

echo ""
echo "=== Prediction Complete ==="
echo "Exit code: ${PREDICT_EXIT_CODE}"
echo "End time: $(date)"
echo "Results saved to: ${OUTPUT_DIR}"

exit ${PREDICT_EXIT_CODE}
