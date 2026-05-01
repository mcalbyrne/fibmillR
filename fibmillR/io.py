"""
File I/O utilities for FibmillR.

Handles reading MRC atlas images, loading/saving annotations,
and exporting detections in various formats.
"""

import json
import logging
from pathlib import Path
from typing import Dict, List, Optional, Tuple, Union

import mrcfile
import numpy as np

logger = logging.getLogger(__name__)


def read_mrc(filepath: Union[str, Path]) -> np.ndarray:
    """
    Read an MRC file and return the image data.

    Args:
        filepath: Path to the MRC file

    Returns:
        2D numpy array containing the image data
    """
    filepath = Path(filepath)
    logger.debug(f"Reading MRC file: {filepath}")

    with mrcfile.open(filepath, permissive=True) as mrc:
        data = mrc.data.copy()

    # Handle 3D stacks (take first slice or average)
    if data.ndim == 3:
        if data.shape[0] == 1:
            data = data[0]
        else:
            logger.warning(f"MRC file contains {data.shape[0]} slices, using first slice")
            data = data[0]

    return data.astype(np.float32)


def normalize_atlas(
    image: np.ndarray,
    percentile_low: float = 1.0,
    percentile_high: float = 99.0
) -> np.ndarray:
    """
    Normalize atlas image using robust percentile-based scaling.

    Args:
        image: Input image array
        percentile_low: Lower percentile for normalization (default 1%)
        percentile_high: Upper percentile for normalization (default 99%)

    Returns:
        Normalized image with values in [0, 1] range
    """
    p_low = np.percentile(image, percentile_low)
    p_high = np.percentile(image, percentile_high)

    if p_high - p_low < 1e-6:
        logger.warning("Image has very low contrast, returning zeros")
        return np.zeros_like(image, dtype=np.float32)

    normalized = (image - p_low) / (p_high - p_low)
    normalized = np.clip(normalized, 0, 1)

    return normalized.astype(np.float32)


# =============================================================================
# Annotation I/O
# =============================================================================

def load_annotations(filepath: Union[str, Path]) -> Dict:
    """
    Load grid square annotations from a JSON file.

    Expected format:
    {
        "image_name": "atlas_001.mrc",
        "image_width": 4096,
        "image_height": 4096,
        "grid_center": [2048, 2048],
        "millable_radius": 1500,
        "squares": [
            {
                "id": 1,
                "bbox": [x1, y1, x2, y2],
                "class": "good_square",
                "selected": true
            },
            ...
        ]
    }

    Args:
        filepath: Path to the JSON annotation file

    Returns:
        Dictionary containing annotation data
    """
    filepath = Path(filepath)
    logger.debug(f"Loading annotations from: {filepath}")

    with open(filepath, 'r') as f:
        annotations = json.load(f)

    return annotations


def save_annotations(
    annotations: Dict,
    filepath: Union[str, Path]
) -> None:
    """
    Save grid square annotations to a JSON file.

    Args:
        annotations: Dictionary containing annotation data
        filepath: Output path for the JSON file
    """
    filepath = Path(filepath)
    filepath.parent.mkdir(parents=True, exist_ok=True)

    with open(filepath, 'w') as f:
        json.dump(annotations, f, indent=2)

    logger.info(f"Saved annotations to: {filepath}")


def save_detections(
    detections: List[Dict],
    filepath: Union[str, Path]
) -> None:
    """
    Save model detections to a JSON file.

    Args:
        detections: List of detection dictionaries containing:
            - bbox: [x1, y1, x2, y2] coordinates
            - class_id: Integer class ID
            - class_name: String class label
            - confidence: Float confidence score
            - center: [cx, cy] center point
        filepath: Output file path
    """
    filepath = Path(filepath)
    filepath.parent.mkdir(parents=True, exist_ok=True)

    # Count by class
    good_count = sum(1 for d in detections if d["class_id"] == 0)
    bad_count = sum(1 for d in detections if d["class_id"] == 1)

    output = {
        "detections": detections,
        "total_count": len(detections),
        "good_square_count": good_count,
        "bad_square_count": bad_count
    }

    with open(filepath, 'w') as f:
        json.dump(output, f, indent=2)

    logger.info(f"Saved {len(detections)} detections to: {filepath}")


def load_detections(filepath: Union[str, Path]) -> List[Dict]:
    """
    Load detections from a JSON file.

    Args:
        filepath: Path to the JSON detection file

    Returns:
        List of detection dictionaries
    """
    filepath = Path(filepath)

    with open(filepath, 'r') as f:
        data = json.load(f)

    return data.get("detections", [])


# =============================================================================
# YOLO Format Conversion
# =============================================================================

def bbox_to_yolo(
    bbox: List[float],
    image_width: int,
    image_height: int
) -> Tuple[float, float, float, float]:
    """
    Convert [x1, y1, x2, y2] bbox to YOLO format [cx, cy, w, h] (normalized).

    Args:
        bbox: [x1, y1, x2, y2] bounding box
        image_width: Image width for normalization
        image_height: Image height for normalization

    Returns:
        Tuple of (cx, cy, w, h) normalized to [0, 1]
    """
    x1, y1, x2, y2 = bbox
    cx = (x1 + x2) / 2 / image_width
    cy = (y1 + y2) / 2 / image_height
    w = (x2 - x1) / image_width
    h = (y2 - y1) / image_height

    return cx, cy, w, h


def yolo_to_bbox(
    yolo_box: Tuple[float, float, float, float],
    image_width: int,
    image_height: int
) -> List[float]:
    """
    Convert YOLO format [cx, cy, w, h] to [x1, y1, x2, y2] bbox.

    Args:
        yolo_box: (cx, cy, w, h) normalized coordinates
        image_width: Image width for denormalization
        image_height: Image height for denormalization

    Returns:
        [x1, y1, x2, y2] bounding box
    """
    cx, cy, w, h = yolo_box
    cx *= image_width
    cy *= image_height
    w *= image_width
    h *= image_height

    x1 = cx - w / 2
    y1 = cy - h / 2
    x2 = cx + w / 2
    y2 = cy + h / 2

    return [x1, y1, x2, y2]


def write_yolo_label(
    filepath: Union[str, Path],
    boxes: List[Dict],
    image_width: int,
    image_height: int
) -> None:
    """
    Write YOLO format label file.

    Args:
        filepath: Output .txt file path
        boxes: List of box dictionaries with 'bbox' and 'class_id'
        image_width: Image width
        image_height: Image height
    """
    filepath = Path(filepath)

    with open(filepath, 'w') as f:
        for box in boxes:
            class_id = box["class_id"]
            cx, cy, w, h = bbox_to_yolo(box["bbox"], image_width, image_height)
            f.write(f"{class_id} {cx:.6f} {cy:.6f} {w:.6f} {h:.6f}\n")


def read_yolo_label(
    filepath: Union[str, Path],
    image_width: int,
    image_height: int
) -> List[Dict]:
    """
    Read YOLO format label file.

    Args:
        filepath: Input .txt file path
        image_width: Image width for denormalization
        image_height: Image height for denormalization

    Returns:
        List of box dictionaries with 'bbox', 'class_id', 'class_name'
    """
    from .engine import CLASSES

    filepath = Path(filepath)
    boxes = []

    if not filepath.exists():
        return boxes

    with open(filepath, 'r') as f:
        for line in f:
            parts = line.strip().split()
            if len(parts) >= 5:
                class_id = int(parts[0])
                cx, cy, w, h = map(float, parts[1:5])
                bbox = yolo_to_bbox((cx, cy, w, h), image_width, image_height)

                boxes.append({
                    "bbox": bbox,
                    "class_id": class_id,
                    "class_name": CLASSES.get(class_id, "unknown"),
                    "center": [(bbox[0] + bbox[2]) / 2, (bbox[1] + bbox[3]) / 2]
                })

    return boxes


# =============================================================================
# Grid Geometry Utilities
# =============================================================================

def is_within_circle(
    point: Tuple[float, float],
    center: Tuple[float, float],
    radius: float
) -> bool:
    """
    Check if a point is within a circle.

    Args:
        point: (x, y) coordinates of the point
        center: (cx, cy) coordinates of the circle center
        radius: Circle radius

    Returns:
        True if point is within the circle
    """
    dx = point[0] - center[0]
    dy = point[1] - center[1]
    return (dx * dx + dy * dy) <= (radius * radius)


def filter_detections_by_circle(
    detections: List[Dict],
    center: Tuple[float, float],
    radius: float
) -> List[Dict]:
    """
    Filter detections to only include those within a circle.

    Args:
        detections: List of detection dictionaries
        center: (cx, cy) circle center
        radius: Circle radius

    Returns:
        Filtered list of detections
    """
    filtered = []
    for det in detections:
        det_center = tuple(det["center"])
        if is_within_circle(det_center, center, radius):
            filtered.append(det)

    return filtered


def compute_grid_center(
    detections: List[Dict],
    method: str = "bbox"
) -> Tuple[float, float]:
    """
    Estimate grid center from detected squares.

    Methods:
    - "bbox": Center of bounding box encompassing all detections (default, most reliable)
    - "circle_fit": Fit a circle to detection centers using least squares
    - "centroid": Simple centroid of all detections
    - "median": Median of all detection centers

    Args:
        detections: List of detection dictionaries
        method: Estimation method to use

    Returns:
        Estimated (cx, cy) grid center
    """
    if not detections:
        return (0, 0)

    xs = np.array([d["center"][0] for d in detections])
    ys = np.array([d["center"][1] for d in detections])

    if method == "bbox":
        # Center of bounding box - most reliable for grid patterns
        min_x, max_x = np.min(xs), np.max(xs)
        min_y, max_y = np.min(ys), np.max(ys)
        return (float((min_x + max_x) / 2), float((min_y + max_y) / 2))

    elif method == "circle_fit":
        # Fit a circle to the detection centers using least squares
        # Use algebraic circle fit
        A = np.column_stack([xs, ys, np.ones_like(xs)])
        b = xs**2 + ys**2

        try:
            result, _, _, _ = np.linalg.lstsq(A, b, rcond=None)
            cx = result[0] / 2
            cy = result[1] / 2
            return (float(cx), float(cy))
        except:
            # Fall back to bbox if circle fit fails
            min_x, max_x = np.min(xs), np.max(xs)
            min_y, max_y = np.min(ys), np.max(ys)
            return (float((min_x + max_x) / 2), float((min_y + max_y) / 2))

    elif method == "median":
        return (float(np.median(xs)), float(np.median(ys)))

    else:  # "centroid"
        return (float(np.mean(xs)), float(np.mean(ys)))


# =============================================================================
# Export Utilities
# =============================================================================

def export_to_csv(
    detections: List[Dict],
    filepath: Union[str, Path],
    include_bad: bool = False
) -> None:
    """
    Export detections to CSV format.

    Args:
        detections: List of detection dictionaries
        filepath: Output CSV file path
        include_bad: Whether to include bad_square detections
    """
    import csv

    filepath = Path(filepath)
    filepath.parent.mkdir(parents=True, exist_ok=True)

    with open(filepath, 'w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(["id", "class", "confidence", "center_x", "center_y",
                        "x1", "y1", "x2", "y2"])

        for i, det in enumerate(detections):
            if not include_bad and det["class_id"] == 1:
                continue

            writer.writerow([
                i,
                det["class_name"],
                f"{det['confidence']:.4f}",
                f"{det['center'][0]:.2f}",
                f"{det['center'][1]:.2f}",
                f"{det['bbox'][0]:.2f}",
                f"{det['bbox'][1]:.2f}",
                f"{det['bbox'][2]:.2f}",
                f"{det['bbox'][3]:.2f}"
            ])

    logger.info(f"Exported detections to: {filepath}")
