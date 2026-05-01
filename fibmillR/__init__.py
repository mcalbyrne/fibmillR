"""
FibmillR - Grid Square Detection for FIB Milling Target Identification

A deep learning tool for training on cryo-EM atlas images to automatically
identify grid squares suitable for FIB milling.
"""

__version__ = "0.1.0"
__author__ = "Matthew Byrne"

from .engine import GridSquareDetector, CLASSES
from .dataset import GridSquareDataset, prepare_annotation_template, create_annotations_from_detections
from .io import (
    read_mrc,
    normalize_atlas,
    load_annotations,
    save_annotations,
    load_detections,
    save_detections,
    export_to_csv,
    filter_detections_by_circle,
    compute_grid_center,
)

__all__ = [
    # Engine
    "GridSquareDetector",
    "CLASSES",
    # Dataset
    "GridSquareDataset",
    "prepare_annotation_template",
    "create_annotations_from_detections",
    # I/O
    "read_mrc",
    "normalize_atlas",
    "load_annotations",
    "save_annotations",
    "load_detections",
    "save_detections",
    "export_to_csv",
    "filter_detections_by_circle",
    "compute_grid_center",
]
