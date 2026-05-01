"""
Neural network engine for FibmillR.

Wraps YOLOv8 for training and inference on grid square detection,
classifying squares as good or bad milling targets.
"""

import logging
from pathlib import Path
from typing import Dict, List, Optional, Tuple, Union

import numpy as np

from .io import normalize_atlas, read_mrc

logger = logging.getLogger(__name__)

# Class definitions
CLASSES = {
    0: "good_square",
    1: "bad_square"
}


class GridSquareDetector:
    """
    Engine for training and running inference with YOLOv8 detection models
    to identify grid squares and classify them as good or bad milling targets.
    """

    def __init__(self, model_path: Optional[Union[str, Path]] = None):
        """
        Initialize the detector.

        Args:
            model_path: Path to a trained model weights file (.pt).
                        If None, will need to call train() first.
        """
        self.model = None
        self.model_path = None

        if model_path:
            self.load_model(model_path)

    def load_model(self, model_path: Union[str, Path]) -> None:
        """
        Load a trained YOLO detection model.

        Args:
            model_path: Path to the model weights file
        """
        from ultralytics import YOLO

        model_path = Path(model_path)
        logger.info(f"Loading model from: {model_path}")

        self.model = YOLO(str(model_path))
        self.model_path = model_path

    def train(
        self,
        data_config: Union[str, Path],
        output_dir: Union[str, Path],
        base_model: str = "yolov8n.pt",
        epochs: int = 100,
        batch_size: int = 16,
        image_size: int = 1024,
        device: Optional[str] = None,
        freeze_layers: int = 0,
        lr0: float = 0.01,
        lrf: float = 0.01,
        patience: int = 50,
        **kwargs
    ) -> Path:
        """
        Train a YOLOv8 detection model on the prepared dataset.

        Args:
            data_config: Path to data.yaml configuration file
            output_dir: Directory to save training outputs
            base_model: Base model to start from (yolov8n.pt, yolov8s.pt, etc.)
            epochs: Number of training epochs
            batch_size: Batch size for training
            image_size: Input image size
            device: Device to use ('cpu', 'cuda', 'mps', or None for auto)
            freeze_layers: Number of backbone layers to freeze (for fine-tuning)
            lr0: Initial learning rate
            lrf: Final learning rate factor
            patience: Early stopping patience
            **kwargs: Additional arguments passed to YOLO.train()

        Returns:
            Path to the best model weights
        """
        from ultralytics import YOLO

        data_config = Path(data_config)
        output_dir = Path(output_dir)
        output_dir.mkdir(parents=True, exist_ok=True)

        logger.info(f"Starting training with base model: {base_model}")
        logger.info(f"Data config: {data_config}")
        logger.info(f"Output directory: {output_dir}")

        # Initialize base model (detection, not segmentation)
        model = YOLO(base_model)

        # Configure device
        if device is None:
            device = self._detect_device()
        logger.info(f"Using device: {device}")

        # Train
        results = model.train(
            data=str(data_config),
            epochs=epochs,
            batch=batch_size,
            imgsz=image_size,
            device=device,
            project=str(output_dir),
            name="train",
            exist_ok=True,
            freeze=freeze_layers,
            lr0=lr0,
            lrf=lrf,
            patience=patience,
            save=True,
            plots=True,
            **kwargs
        )

        # Load best model
        best_path = output_dir / "train" / "weights" / "best.pt"
        if best_path.exists():
            self.load_model(best_path)
            logger.info(f"Training complete. Best model saved to: {best_path}")
            return best_path
        else:
            # Fallback to last
            last_path = output_dir / "train" / "weights" / "last.pt"
            self.load_model(last_path)
            logger.info(f"Training complete. Model saved to: {last_path}")
            return last_path

    def predict(
        self,
        image_path: Union[str, Path],
        output_dir: Optional[Union[str, Path]] = None,
        conf_threshold: float = 0.25,
        iou_threshold: float = 0.45,
        tile_size: int = 1024,
        overlap: float = 0.2,
        device: Optional[str] = None
    ) -> List[Dict]:
        """
        Run inference on an atlas image to detect grid squares.

        Args:
            image_path: Path to input MRC file or image
            output_dir: Optional directory to save results
            conf_threshold: Confidence threshold for detections
            iou_threshold: IoU threshold for NMS
            tile_size: Size of tiles for inference (0 = no tiling)
            overlap: Overlap between tiles
            device: Device to use for inference

        Returns:
            List of detection dictionaries with:
                - bbox: [x1, y1, x2, y2] coordinates
                - class_id: 0 (good_square) or 1 (bad_square)
                - class_name: "good_square" or "bad_square"
                - confidence: detection confidence
                - center: [cx, cy] center point
        """
        if self.model is None:
            raise RuntimeError("No model loaded. Call load_model() or train() first.")

        image_path = Path(image_path)
        logger.info(f"Running inference on: {image_path}")

        # Read and normalize image
        if image_path.suffix.lower() == '.mrc':
            image = read_mrc(image_path)
            image = normalize_atlas(image)
            image = self._grayscale_to_rgb(image)
        else:
            from PIL import Image
            image = np.array(Image.open(image_path))

        h, w = image.shape[:2]

        # Configure device
        if device is None:
            device = self._detect_device()

        # Run inference (with or without tiling)
        if tile_size > 0 and (h > tile_size or w > tile_size):
            all_detections = self._predict_tiled(
                image, tile_size, overlap, conf_threshold, iou_threshold, device
            )
        else:
            all_detections = self._predict_single(
                image, conf_threshold, iou_threshold, device
            )

        logger.info(f"Found {len(all_detections)} grid squares")

        # Count by class
        good_count = sum(1 for d in all_detections if d["class_id"] == 0)
        bad_count = sum(1 for d in all_detections if d["class_id"] == 1)
        logger.info(f"  Good squares: {good_count}, Bad squares: {bad_count}")

        # Save results if output directory specified
        if output_dir:
            output_dir = Path(output_dir)
            output_dir.mkdir(parents=True, exist_ok=True)

            from .io import save_detections
            output_file = output_dir / f"{image_path.stem}_detections.json"
            save_detections(all_detections, output_file)

        return all_detections

    def _predict_single(
        self,
        image: np.ndarray,
        conf_threshold: float,
        iou_threshold: float,
        device: str
    ) -> List[Dict]:
        """Run inference on a single image without tiling."""
        results = self.model.predict(
            image,
            conf=conf_threshold,
            iou=iou_threshold,
            device=device,
            verbose=False
        )

        detections = []
        for result in results:
            if result.boxes is not None:
                boxes = result.boxes
                for i in range(len(boxes)):
                    bbox = boxes.xyxy[i].cpu().numpy().tolist()
                    class_id = int(boxes.cls[i].cpu().numpy())
                    conf = float(boxes.conf[i].cpu().numpy())

                    cx = (bbox[0] + bbox[2]) / 2
                    cy = (bbox[1] + bbox[3]) / 2

                    detections.append({
                        "bbox": bbox,
                        "class_id": class_id,
                        "class_name": CLASSES.get(class_id, "unknown"),
                        "confidence": conf,
                        "center": [cx, cy]
                    })

        return detections

    def _predict_tiled(
        self,
        image: np.ndarray,
        tile_size: int,
        overlap: float,
        conf_threshold: float,
        iou_threshold: float,
        device: str
    ) -> List[Dict]:
        """Run inference with tiling for large images."""
        h, w = image.shape[:2]
        stride = int(tile_size * (1 - overlap))

        all_detections = []

        y = 0
        while y < h:
            x = 0
            while x < w:
                # Extract tile
                y_end = min(y + tile_size, h)
                x_end = min(x + tile_size, w)

                tile = image[y:y_end, x:x_end]

                # Pad if necessary
                if tile.shape[0] < tile_size or tile.shape[1] < tile_size:
                    padded = np.zeros((tile_size, tile_size, 3), dtype=tile.dtype)
                    padded[:tile.shape[0], :tile.shape[1]] = tile
                    tile = padded

                # Run inference on tile
                tile_detections = self._predict_single(
                    tile, conf_threshold, iou_threshold, device
                )

                # Convert to global coordinates
                for det in tile_detections:
                    det["bbox"][0] += x
                    det["bbox"][1] += y
                    det["bbox"][2] += x
                    det["bbox"][3] += y
                    det["center"][0] += x
                    det["center"][1] += y
                    all_detections.append(det)

                x += stride
            y += stride

        # Apply NMS to remove duplicates from overlapping tiles
        all_detections = self._apply_nms(all_detections, iou_threshold)

        return all_detections

    def _apply_nms(
        self,
        detections: List[Dict],
        iou_threshold: float
    ) -> List[Dict]:
        """Apply non-maximum suppression to remove duplicate detections."""
        if not detections:
            return []

        # Sort by confidence (highest first)
        detections = sorted(detections, key=lambda x: x["confidence"], reverse=True)

        kept = []
        used = [False] * len(detections)

        for i, det in enumerate(detections):
            if used[i]:
                continue

            used[i] = True
            kept.append(det)

            # Mark overlapping detections of same class as used
            for j in range(i + 1, len(detections)):
                if used[j]:
                    continue
                if detections[j]["class_id"] != det["class_id"]:
                    continue

                iou = self._bbox_iou(det["bbox"], detections[j]["bbox"])
                if iou > iou_threshold:
                    used[j] = True

        return kept

    def _bbox_iou(self, box1: List[float], box2: List[float]) -> float:
        """Calculate IoU between two bounding boxes."""
        x1 = max(box1[0], box2[0])
        y1 = max(box1[1], box2[1])
        x2 = min(box1[2], box2[2])
        y2 = min(box1[3], box2[3])

        if x2 <= x1 or y2 <= y1:
            return 0.0

        intersection = (x2 - x1) * (y2 - y1)

        area1 = (box1[2] - box1[0]) * (box1[3] - box1[1])
        area2 = (box2[2] - box2[0]) * (box2[3] - box2[1])
        union = area1 + area2 - intersection

        return intersection / union if union > 0 else 0.0

    def predict_batch(
        self,
        input_dir: Union[str, Path],
        output_dir: Union[str, Path],
        **kwargs
    ) -> Dict[str, List[Dict]]:
        """
        Run inference on all images in a directory.

        Args:
            input_dir: Directory containing MRC/image files
            output_dir: Directory to save results
            **kwargs: Additional arguments passed to predict()

        Returns:
            Dictionary mapping filename to detections
        """
        from tqdm import tqdm

        input_dir = Path(input_dir)
        output_dir = Path(output_dir)
        output_dir.mkdir(parents=True, exist_ok=True)

        # Find all image files
        extensions = ['.mrc', '.MRC', '.png', '.jpg', '.jpeg', '.tif', '.tiff']
        image_files = []
        for ext in extensions:
            image_files.extend(input_dir.glob(f"*{ext}"))

        logger.info(f"Processing {len(image_files)} files")

        results = {}
        for image_file in tqdm(image_files, desc="Predicting"):
            detections = self.predict(image_file, output_dir, **kwargs)
            results[image_file.name] = detections

        return results

    def _detect_device(self) -> str:
        """Auto-detect the best available device."""
        import torch

        if torch.cuda.is_available():
            return "cuda"
        elif hasattr(torch.backends, "mps") and torch.backends.mps.is_available():
            return "mps"
        else:
            return "cpu"

    def _grayscale_to_rgb(self, image: np.ndarray) -> np.ndarray:
        """Convert normalized grayscale to RGB uint8."""
        img_uint8 = (image * 255).astype(np.uint8)
        return np.stack([img_uint8, img_uint8, img_uint8], axis=-1)
