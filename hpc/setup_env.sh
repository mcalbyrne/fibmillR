#!/bin/bash
#
# FibmillR HPC Environment Setup
# Run this script once to create the virtual environment
#
# Usage: bash setup_env.sh
#

set -e

# ============================================================================
# CONFIGURATION - Adjust these for your HPC system
# ============================================================================

# Common module names (modify based on your HPC's available modules)
# Run 'module avail' to see what's available on your system
PYTHON_MODULE="python/3.10"      # or python/3.11, anaconda3, etc.
CUDA_MODULE="cuda/11.8"          # or cuda/12.1, cudatoolkit, etc.
# Some HPCs also need: cudnn, gcc, etc.

# Virtual environment location
VENV_DIR="${HOME}/envs/fibmillr"

# ============================================================================
# SETUP
# ============================================================================

echo "=== FibmillR HPC Environment Setup ==="
echo ""

# Load modules
echo "Loading modules..."
module purge
module load ${PYTHON_MODULE}
module load ${CUDA_MODULE}

# Show loaded modules
echo "Loaded modules:"
module list

# Check CUDA
echo ""
echo "CUDA version:"
nvcc --version 2>/dev/null || echo "nvcc not in PATH (this may be OK)"

# Create virtual environment
echo ""
echo "Creating virtual environment at ${VENV_DIR}..."
mkdir -p "$(dirname ${VENV_DIR})"

if [ -d "${VENV_DIR}" ]; then
    echo "Virtual environment already exists. Removing and recreating..."
    rm -rf "${VENV_DIR}"
fi

python -m venv "${VENV_DIR}"

# Activate and install
echo ""
echo "Activating environment and installing packages..."
source "${VENV_DIR}/bin/activate"

# Upgrade pip
pip install --upgrade pip

# Install PyTorch with CUDA support
# Check https://pytorch.org/get-started/locally/ for the correct command for your CUDA version
echo ""
echo "Installing PyTorch with CUDA support..."
pip install torch torchvision --index-url https://download.pytorch.org/whl/cu118

# Install fibmillR and dependencies
echo ""
echo "Installing fibmillR..."
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
pip install -e "${SCRIPT_DIR}/.."

# Verify installation
echo ""
echo "=== Verifying Installation ==="
python -c "
import torch
print(f'PyTorch version: {torch.__version__}')
print(f'CUDA available: {torch.cuda.is_available()}')
if torch.cuda.is_available():
    print(f'CUDA version: {torch.version.cuda}')
    print(f'GPU count: {torch.cuda.device_count()}')
    print(f'GPU name: {torch.cuda.get_device_name(0)}')
"

echo ""
echo "=== Setup Complete ==="
echo ""
echo "To use this environment in your jobs, add these lines to your SLURM scripts:"
echo ""
echo "    module purge"
echo "    module load ${PYTHON_MODULE}"
echo "    module load ${CUDA_MODULE}"
echo "    source ${VENV_DIR}/bin/activate"
echo ""
