"""
Dataset preparation for FibmillR.

Handles tiling of large atlas images into smaller tiles suitable for
YOLO detection training with two-class grid square detection.
"""

import logging
import math
import shutil
from pathlib import Path
from typing import Dict, List, Optional, Tuple, Union

import numpy as np
from PIL import Image
from tqdm import tqdm

from .io import (
    load_annotations,
    normalize_atlas,
    read_mrc,
    bbox_to_yolo,
    yolo_to_bbox,
)
from .engine import CLASSES

logger = logging.getLogger(__name__)


class GridSquareDataset:
    """
    Handles preparation of atlas images and grid square annotations for YOLO training.

    Atlas images are typically large (4K-8K pixels) and need to be split into
    smaller tiles for efficient GPU processing. This class handles:
    - Slicing images into overlapping tiles
    - Converting bounding box annotations to tile-local coordinates
    - Generating YOLO-format detection labels (good_square=0, bad_square=1)
    - Creating train/val splits
    """

    def __init__(
        self,
        tile_size: int = 1024,
        overlap: float = 0.2,
        min_box_area: int = 100,
        min_box_visibility: float = 0.3
    ):
        """
        Initialize the GridSquareDataset.

        Args:
            tile_size: Size of square tiles in pixels
            overlap: Fraction of overlap between adjacent tiles (0.0-0.5)
            min_box_area: Minimum area for a box to be included in labels
            min_box_visibility: Minimum fraction of box visible in tile to include
        """
        self.tile_size = tile_size
        self.overlap = overlap
        self.stride = int(tile_size * (1 - overlap))
        self.min_box_area = min_box_area
        self.min_box_visibility = min_box_visibility

        logger.info(
            f"GridSquareDataset initialized: tile_size={tile_size}, "
            f"overlap={overlap}, stride={self.stride}"
        )

    def prepare_dataset(
        self,
        input_dir: Union[str, Path],
        output_dir: Union[str, Path],
        val_split: float = 0.2
    ) -> Path:
        """
        Prepare a complete YOLO-format dataset from atlas images.

        Expects input directory structure:
        input_dir/
            atlas1.mrc
            atlas1.json  # Annotations with squares and selections
            atlas2.mrc
            atlas2.json
            ...

        Creates output structure:
        output_dir/
            train/
                images/
                labels/
            val/
                images/
                labels/
            data.yaml

        Args:
            input_dir: Directory containing MRC files and JSON annotations
            output_dir: Output directory for the dataset
            val_split: Fraction of data for validation

        Returns:
            Path to the generated data.yaml config file
        """
        input_dir = Path(input_dir)
        output_dir = Path(output_dir)

        # Create output structure
        train_images = output_dir / "train" / "images"
        train_labels = output_dir / "train" / "labels"
        val_images = output_dir / "val" / "images"
        val_labels = output_dir / "val" / "labels"

        for d in [train_images, train_labels, val_images, val_labels]:
            d.mkdir(parents=True, exist_ok=True)

        # Find all MRC files with corresponding JSON annotations
        mrc_files = list(input_dir.glob("*.mrc")) + list(input_dir.glob("*.MRC"))
        annotated_files = []

        for mrc_file in mrc_files:
            json_file = mrc_file.with_suffix(".json")
            if json_file.exists():
                annotated_files.append(mrc_file)
            else:
                logger.warning(f"No annotations found for {mrc_file.name}, skipping")

        logger.info(f"Found {len(annotated_files)} annotated atlas files")

        if not annotated_files:
            raise ValueError(f"No annotated MRC files found in {input_dir}")

        # Split into train/val
        np.random.shuffle(annotated_files)
        n_val = max(1, int(len(annotated_files) * val_split))
        val_files = annotated_files[:n_val]
        train_files = annotated_files[n_val:]

        logger.info(f"Train: {len(train_files)} files, Val: {len(val_files)} files")

        # Process each split
        train_stats = {"good": 0, "bad": 0, "tiles": 0}
        val_stats = {"good": 0, "bad": 0, "tiles": 0}

        for mrc_file in tqdm(train_files, desc="Processing train"):
            stats = self._process_atlas(mrc_file, train_images, train_labels)
            train_stats["good"] += stats["good"]
            train_stats["bad"] += stats["bad"]
            train_stats["tiles"] += stats["tiles"]

        for mrc_file in tqdm(val_files, desc="Processing val"):
            stats = self._process_atlas(mrc_file, val_images, val_labels)
            val_stats["good"] += stats["good"]
            val_stats["bad"] += stats["bad"]
            val_stats["tiles"] += stats["tiles"]

        logger.info(f"Train set: {train_stats['tiles']} tiles, "
                   f"{train_stats['good']} good squares, {train_stats['bad']} bad squares")
        logger.info(f"Val set: {val_stats['tiles']} tiles, "
                   f"{val_stats['good']} good squares, {val_stats['bad']} bad squares")

        # Generate data.yaml
        data_yaml = self._generate_data_yaml(output_dir)

        return data_yaml

    def _process_atlas(
        self,
        mrc_path: Path,
        images_dir: Path,
        labels_dir: Path
    ) -> Dict[str, int]:
        """
        Process a single atlas image: tile and generate labels.

        Returns statistics about processed data.
        """
        stats = {"good": 0, "bad": 0, "tiles": 0}

        # Read and normalize image
        image = read_mrc(mrc_path)
        image = normalize_atlas(image)
        h, w = image.shape

        # Load annotations
        json_path = mrc_path.with_suffix(".json")
        annotations = load_annotations(json_path)
        boxes = self._extract_boxes_from_annotations(annotations)

        # Generate tiles
        base_name = mrc_path.stem
        tiles = self._generate_tiles(image, base_name)

        # Save tiles and labels
        for tile_info in tiles:
            tile_name = tile_info["name"]
            tile_data = tile_info["data"]
            tile_x = tile_info["x"]
            tile_y = tile_info["y"]

            # Get labels for this tile
            tile_labels = self._get_tile_labels(
                boxes, tile_x, tile_y, self.tile_size, self.tile_size
            )

            # Convert to RGB and save image
            tile_rgb = self._grayscale_to_rgb(tile_data)
            tile_path = images_dir / f"{tile_name}.jpg"
            Image.fromarray(tile_rgb).save(tile_path, quality=95)

            # Save label file
            label_path = labels_dir / f"{tile_name}.txt"
            self._save_yolo_labels(tile_labels, label_path, self.tile_size, self.tile_size)

            # Update stats
            stats["tiles"] += 1
            for box in tile_labels:
                if box["class_id"] == 0:
                    stats["good"] += 1
                else:
                    stats["bad"] += 1

        return stats

    def _extract_boxes_from_annotations(
        self,
        annotations: Dict
    ) -> List[Dict]:
        """
        Extract bounding boxes from annotation dictionary.

        Annotations format:
        {
            "grid_center": [cx, cy],          # optional, only used if rotation != 0
            "grid_rotation": 0.0,             # optional, degrees
            "grid_offset": [ox, oy],          # optional, pixels
            "local_rotation": false,          # optional
            "squares": [
                {"id": 1, "bbox": [x1,y1,x2,y2], "selected": true/false},
                ...
            ]
        }

        The GUI stores raw axis-aligned bboxes and applies grid_rotation /
        grid_offset only at render time. To make training labels match what
        the operator saw on screen, the same transform is applied here, then
        the rotated quad is wrapped in an axis-aligned bbox (YOLO format).

        Selected squares become class 0 (good_square).
        Unselected squares become class 1 (bad_square).
        """
        rotation_deg = float(annotations.get("grid_rotation", 0.0))
        offset = annotations.get("grid_offset", [0, 0]) or [0, 0]
        offset_x = float(offset[0])
        offset_y = float(offset[1])
        local_rotation = bool(annotations.get("local_rotation", False))

        grid_center = annotations.get("grid_center") or [0.0, 0.0]
        gc_x = float(grid_center[0])
        gc_y = float(grid_center[1])

        has_transform = (
            abs(rotation_deg) > 1e-9 or offset_x != 0.0 or offset_y != 0.0
        )

        if has_transform:
            radians = math.radians(rotation_deg)
            cos_a = math.cos(radians)
            sin_a = math.sin(radians)
            logger.debug(
                f"Applying grid transform: rotation={rotation_deg}deg, "
                f"offset=({offset_x},{offset_y}), local={local_rotation}"
            )

        boxes = []

        for square in annotations.get("squares", []):
            bbox = square.get("bbox")
            if bbox is None:
                continue

            x1, y1, x2, y2 = bbox

            if has_transform:
                if local_rotation:
                    # Rotate each square around its own center, then translate.
                    # Matches ImageViewer.cpp:1102-1118 which uses box.width()/2
                    # for both axes (so squares are assumed square).
                    cx = (x1 + x2) / 2.0
                    cy = (y1 + y2) / 2.0
                    half = (x2 - x1) / 2.0
                    corner_offsets = [
                        (-half, -half), (half, -half),
                        (half, half),   (-half, half),
                    ]
                    corners = []
                    for ox, oy in corner_offsets:
                        rx = ox * cos_a - oy * sin_a
                        ry = ox * sin_a + oy * cos_a
                        corners.append((cx + rx + offset_x,
                                        cy + ry + offset_y))
                else:
                    # Rotate every corner around the grid center, then translate.
                    # Matches ImageViewer.cpp:1119-1136.
                    raw_corners = [(x1, y1), (x2, y1), (x2, y2), (x1, y2)]
                    corners = []
                    for px, py in raw_corners:
                        dx = px - gc_x
                        dy = py - gc_y
                        rx = gc_x + dx * cos_a - dy * sin_a + offset_x
                        ry = gc_y + dx * sin_a + dy * cos_a + offset_y
                        corners.append((rx, ry))

                xs = [c[0] for c in corners]
                ys = [c[1] for c in corners]
                x1, y1, x2, y2 = min(xs), min(ys), max(xs), max(ys)

            is_selected = square.get("selected", False)
            class_id = 0 if is_selected else 1

            boxes.append({
                "bbox": [x1, y1, x2, y2],
                "class_id": class_id,
                "class_name": CLASSES[class_id]
            })

        return boxes

    def _generate_tiles(
        self,
        image: np.ndarray,
        base_name: str
    ) -> List[Dict]:
        """
        Generate overlapping tiles from an image.
        """
        h, w = image.shape
        tiles = []

        y = 0
        tile_idx = 0
        while y < h:
            x = 0
            while x < w:
                # Extract tile (with padding if at edge)
                y_end = min(y + self.tile_size, h)
                x_end = min(x + self.tile_size, w)

                tile = np.zeros((self.tile_size, self.tile_size), dtype=np.float32)
                tile[:y_end - y, :x_end - x] = image[y:y_end, x:x_end]

                tiles.append({
                    "name": f"{base_name}_tile_{tile_idx:04d}",
                    "data": tile,
                    "x": x,
                    "y": y
                })

                tile_idx += 1
                x += self.stride

            y += self.stride

        logger.debug(f"Generated {len(tiles)} tiles from {base_name}")
        return tiles

    def _grayscale_to_rgb(self, image: np.ndarray) -> np.ndarray:
        """
        Convert normalized grayscale to 8-bit RGB.
        """
        img_uint8 = (image * 255).astype(np.uint8)
        return np.stack([img_uint8, img_uint8, img_uint8], axis=-1)

    def _get_tile_labels(
        self,
        boxes: List[Dict],
        tile_x: int,
        tile_y: int,
        tile_w: int,
        tile_h: int
    ) -> List[Dict]:
        """
        Get labels for boxes that intersect with a tile.

        Boxes are clipped to tile boundaries and filtered by visibility.
        """
        labels = []

        for box in boxes:
            bbox = box["bbox"]
            x1, y1, x2, y2 = bbox

            # Convert to tile-local coordinates
            local_x1 = x1 - tile_x
            local_y1 = y1 - tile_y
            local_x2 = x2 - tile_x
            local_y2 = y2 - tile_y

            # Skip if entirely outside tile
            if local_x2 <= 0 or local_x1 >= tile_w:
                continue
            if local_y2 <= 0 or local_y1 >= tile_h:
                continue

            # Calculate original box area
            orig_area = (x2 - x1) * (y2 - y1)
            if orig_area < self.min_box_area:
                continue

            # Clip to tile bounds
            clipped_x1 = max(0, local_x1)
            clipped_y1 = max(0, local_y1)
            clipped_x2 = min(tile_w, local_x2)
            clipped_y2 = min(tile_h, local_y2)

            # Check visibility ratio
            clipped_area = (clipped_x2 - clipped_x1) * (clipped_y2 - clipped_y1)
            visibility = clipped_area / orig_area

            if visibility < self.min_box_visibility:
                continue

            if clipped_area < self.min_box_area:
                continue

            labels.append({
                "bbox": [clipped_x1, clipped_y1, clipped_x2, clipped_y2],
                "class_id": box["class_id"],
                "class_name": box["class_name"]
            })

        return labels

    def _save_yolo_labels(
        self,
        labels: List[Dict],
        filepath: Path,
        image_width: int,
        image_height: int
    ) -> None:
        """
        Save labels in YOLO detection format.

        Format: class_id center_x center_y width height (all normalized 0-1)
        """
        with open(filepath, 'w') as f:
            for label in labels:
                class_id = label["class_id"]
                cx, cy, w, h = bbox_to_yolo(
                    label["bbox"], image_width, image_height
                )
                f.write(f"{class_id} {cx:.6f} {cy:.6f} {w:.6f} {h:.6f}\n")

    def _generate_data_yaml(self, output_dir: Path) -> Path:
        """
        Generate YOLO data.yaml configuration file.
        """
        yaml_content = f"""# FibmillR Dataset Configuration
# Auto-generated by GridSquareDataset
# Two-class detection: good_square (milling targets) and bad_square

path: {output_dir.absolute()}
train: train/images
val: val/images

# Classes
names:
  0: good_square
  1: bad_square

# Number of classes
nc: 2
"""

        yaml_path = output_dir / "data.yaml"
        with open(yaml_path, 'w') as f:
            f.write(yaml_content)

        logger.info(f"Generated data.yaml at {yaml_path}")
        return yaml_path


def prepare_annotation_template(
    mrc_path: Union[str, Path],
    output_path: Optional[Union[str, Path]] = None
) -> Path:
    """
    Create a template JSON annotation file for manual annotation.

    The user can then fill in the squares array with detected/selected squares.

    Args:
        mrc_path: Path to the MRC file
        output_path: Optional output path (default: same name with .json)

    Returns:
        Path to the created annotation file
    """
    import json

    mrc_path = Path(mrc_path)

    if output_path is None:
        output_path = mrc_path.with_suffix(".json")
    else:
        output_path = Path(output_path)

    # Read MRC to get dimensions
    image = read_mrc(mrc_path)
    h, w = image.shape

    # Create template annotation
    template = {
        "image_name": mrc_path.name,
        "image_width": w,
        "image_height": h,
        "grid_center": [w // 2, h // 2],
        "millable_radius": min(w, h) // 3,
        "squares": []
    }

    # Save as JSON
    with open(output_path, 'w') as f:
        json.dump(template, f, indent=2)

    logger.info(f"Created annotation template: {output_path} ({w}x{h})")
    return output_path


def create_annotations_from_detections(
    detections: List[Dict],
    image_path: Union[str, Path],
    output_path: Optional[Union[str, Path]] = None,
    grid_center: Optional[Tuple[float, float]] = None,
    millable_radius: Optional[float] = None
) -> Path:
    """
    Create an annotation JSON file from model detections.

    This allows users to review and modify model predictions before
    using them for training.

    Args:
        detections: List of detection dictionaries from the model
        image_path: Path to the source image
        output_path: Optional output path
        grid_center: Optional grid center point
        millable_radius: Optional millable zone radius

    Returns:
        Path to the created annotation file
    """
    import json

    image_path = Path(image_path)

    if output_path is None:
        output_path = image_path.with_suffix(".json")
    else:
        output_path = Path(output_path)

    # Get image dimensions
    if image_path.suffix.lower() == '.mrc':
        image = read_mrc(image_path)
        h, w = image.shape
    else:
        from PIL import Image
        img = Image.open(image_path)
        w, h = img.size

    # Default grid center to image center
    if grid_center is None:
        grid_center = (w / 2, h / 2)

    # Default millable radius
    if millable_radius is None:
        millable_radius = min(w, h) // 3

    # Convert detections to squares format
    squares = []
    for i, det in enumerate(detections):
        squares.append({
            "id": i + 1,
            "bbox": det["bbox"],
            "class": det["class_name"],
            "confidence": det["confidence"],
            "selected": det["class_id"] == 0,  # good_square = selected
            "center": det["center"]
        })

    annotations = {
        "image_name": image_path.name,
        "image_width": w,
        "image_height": h,
        "grid_center": list(grid_center),
        "millable_radius": millable_radius,
        "squares": squares
    }

    with open(output_path, 'w') as f:
        json.dump(annotations, f, indent=2)

    logger.info(f"Created annotations from {len(detections)} detections: {output_path}")
    return output_path


# Alias for backward compatibility
AtlasTiler = GridSquareDataset
