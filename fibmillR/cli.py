"""
Command-line interface for FibmillR.

Provides subcommands for:
- prep: Prepare training dataset from atlas images with annotations
- train: Train a grid square detection model (good/bad classification)
- predict: Run inference on new atlas images to detect grid squares
- init: Create template annotation files for manual annotation
- export: Export detections to various formats (CSV, JSON)
"""

import argparse
import logging
import sys
from pathlib import Path


def setup_logging(verbose: bool = False) -> None:
    """Configure logging for the CLI."""
    level = logging.DEBUG if verbose else logging.INFO
    logging.basicConfig(
        level=level,
        format="%(asctime)s [%(levelname)s] %(name)s: %(message)s",
        datefmt="%Y-%m-%d %H:%M:%S"
    )


def cmd_prep(args: argparse.Namespace) -> int:
    """Prepare training dataset from atlas images and annotations."""
    from .dataset import GridSquareDataset

    setup_logging(args.verbose)
    logger = logging.getLogger(__name__)

    logger.info("Preparing grid square detection dataset...")
    logger.info(f"Input directory: {args.input_dir}")
    logger.info(f"Output directory: {args.output_dir}")

    dataset = GridSquareDataset(
        tile_size=args.tile_size,
        overlap=args.overlap,
        min_box_area=args.min_area,
        min_box_visibility=args.min_visibility
    )

    try:
        data_yaml = dataset.prepare_dataset(
            input_dir=args.input_dir,
            output_dir=args.output_dir,
            val_split=args.val_split
        )
        logger.info(f"Dataset prepared successfully!")
        logger.info(f"Data config: {data_yaml}")
        return 0

    except Exception as e:
        logger.error(f"Failed to prepare dataset: {e}")
        if args.verbose:
            import traceback
            traceback.print_exc()
        return 1


def cmd_train(args: argparse.Namespace) -> int:
    """Train a grid square detection model."""
    from .engine import GridSquareDetector

    setup_logging(args.verbose)
    logger = logging.getLogger(__name__)

    logger.info("Starting training...")
    logger.info(f"Data config: {args.data_config}")
    logger.info(f"Output directory: {args.output_dir}")
    logger.info(f"Base model: {args.base_model}")
    logger.info(f"Epochs: {args.epochs}")

    detector = GridSquareDetector()

    try:
        best_model = detector.train(
            data_config=args.data_config,
            output_dir=args.output_dir,
            base_model=args.base_model,
            epochs=args.epochs,
            batch_size=args.batch_size,
            image_size=args.image_size,
            device=args.device,
            freeze_layers=args.freeze,
            lr0=args.lr0,
            lrf=args.lrf,
            patience=args.patience
        )
        logger.info(f"Training complete!")
        logger.info(f"Best model: {best_model}")
        return 0

    except Exception as e:
        logger.error(f"Training failed: {e}")
        if args.verbose:
            import traceback
            traceback.print_exc()
        return 1


def cmd_predict(args: argparse.Namespace) -> int:
    """Run inference on atlas images to detect grid squares."""
    from .engine import GridSquareDetector

    setup_logging(args.verbose)
    logger = logging.getLogger(__name__)

    logger.info("Running inference...")
    logger.info(f"Model: {args.model}")
    logger.info(f"Input: {args.input}")
    logger.info(f"Output directory: {args.output_dir}")

    detector = GridSquareDetector(model_path=args.model)

    try:
        input_path = Path(args.input)

        if input_path.is_dir():
            # Batch prediction
            results = detector.predict_batch(
                input_dir=input_path,
                output_dir=args.output_dir,
                conf_threshold=args.conf,
                iou_threshold=args.iou,
                tile_size=args.tile_size,
                overlap=args.overlap,
                device=args.device
            )
            total_good = 0
            total_bad = 0
            for preds in results.values():
                total_good += sum(1 for p in preds if p["class_id"] == 0)
                total_bad += sum(1 for p in preds if p["class_id"] == 1)

            logger.info(f"Processed {len(results)} files")
            logger.info(f"Total: {total_good} good squares, {total_bad} bad squares")

        else:
            # Single file prediction
            predictions = detector.predict(
                image_path=input_path,
                output_dir=args.output_dir,
                conf_threshold=args.conf,
                iou_threshold=args.iou,
                tile_size=args.tile_size,
                overlap=args.overlap,
                device=args.device
            )
            good_count = sum(1 for p in predictions if p["class_id"] == 0)
            bad_count = sum(1 for p in predictions if p["class_id"] == 1)
            logger.info(f"Found {len(predictions)} grid squares:")
            logger.info(f"  Good squares (milling targets): {good_count}")
            logger.info(f"  Bad squares: {bad_count}")

            # Optionally create annotation file from predictions
            if args.create_annotations:
                from .dataset import create_annotations_from_detections
                ann_path = create_annotations_from_detections(
                    predictions, input_path,
                    grid_center=None,
                    millable_radius=None
                )
                logger.info(f"Created annotation file: {ann_path}")

        return 0

    except Exception as e:
        logger.error(f"Prediction failed: {e}")
        if args.verbose:
            import traceback
            traceback.print_exc()
        return 1


def cmd_init(args: argparse.Namespace) -> int:
    """Create template annotation files for manual annotation."""
    from .dataset import prepare_annotation_template

    setup_logging(args.verbose)
    logger = logging.getLogger(__name__)

    input_path = Path(args.input)

    try:
        if input_path.is_dir():
            mrc_files = list(input_path.glob("*.mrc")) + list(input_path.glob("*.MRC"))
            logger.info(f"Creating annotation templates for {len(mrc_files)} files...")

            for mrc_file in mrc_files:
                ann_path = prepare_annotation_template(mrc_file)
                logger.info(f"Created: {ann_path}")

        else:
            ann_path = prepare_annotation_template(input_path, args.output)
            logger.info(f"Created: {ann_path}")

        logger.info("Edit the JSON files to add grid square annotations.")
        logger.info("Use the GUI for interactive annotation.")

        return 0

    except Exception as e:
        logger.error(f"Failed to create annotation template: {e}")
        if args.verbose:
            import traceback
            traceback.print_exc()
        return 1


def cmd_export(args: argparse.Namespace) -> int:
    """Export detections to various formats."""
    from .io import load_detections, export_to_csv

    setup_logging(args.verbose)
    logger = logging.getLogger(__name__)

    input_path = Path(args.input)
    output_path = Path(args.output)

    try:
        # Load detections
        detections = load_detections(input_path)
        logger.info(f"Loaded {len(detections)} detections from {input_path}")

        # Export based on format
        if args.format == "csv":
            export_to_csv(
                detections,
                output_path,
                include_bad=args.include_bad
            )
        else:
            # Default JSON export (just copy with filtering)
            if not args.include_bad:
                detections = [d for d in detections if d["class_id"] == 0]

            from .io import save_detections
            save_detections(detections, output_path)

        logger.info(f"Exported to: {output_path}")
        return 0

    except Exception as e:
        logger.error(f"Export failed: {e}")
        if args.verbose:
            import traceback
            traceback.print_exc()
        return 1


def cmd_filter(args: argparse.Namespace) -> int:
    """Filter detections by millable circle."""
    from .io import load_detections, save_detections, filter_detections_by_circle

    setup_logging(args.verbose)
    logger = logging.getLogger(__name__)

    try:
        detections = load_detections(args.input)
        logger.info(f"Loaded {len(detections)} detections")

        # Filter by millable circle
        center = (args.center_x, args.center_y)
        filtered = filter_detections_by_circle(detections, center, args.radius)

        logger.info(f"Filtered to {len(filtered)} detections within millable zone")

        # Save filtered detections
        save_detections(filtered, args.output)
        logger.info(f"Saved to: {args.output}")

        return 0

    except Exception as e:
        logger.error(f"Filter failed: {e}")
        if args.verbose:
            import traceback
            traceback.print_exc()
        return 1


def main() -> int:
    """Main entry point for the CLI."""
    parser = argparse.ArgumentParser(
        prog="fibmillR",
        description="FibmillR - Grid Square Detection for FIB Milling Target Identification"
    )
    parser.add_argument(
        "--version",
        action="version",
        version="%(prog)s 0.1.0"
    )

    subparsers = parser.add_subparsers(dest="command", help="Available commands")

    # prep command
    prep_parser = subparsers.add_parser(
        "prep",
        help="Prepare training dataset from annotated atlas images"
    )
    prep_parser.add_argument(
        "--input-dir", "-i",
        required=True,
        help="Directory containing MRC files and JSON annotations"
    )
    prep_parser.add_argument(
        "--output-dir", "-o",
        required=True,
        help="Output directory for the YOLO dataset"
    )
    prep_parser.add_argument(
        "--tile-size",
        type=int,
        default=1024,
        help="Size of tiles in pixels (default: 1024)"
    )
    prep_parser.add_argument(
        "--overlap",
        type=float,
        default=0.2,
        help="Overlap between tiles (default: 0.2)"
    )
    prep_parser.add_argument(
        "--val-split",
        type=float,
        default=0.2,
        help="Fraction of data for validation (default: 0.2)"
    )
    prep_parser.add_argument(
        "--min-area",
        type=int,
        default=100,
        help="Minimum box area in pixels (default: 100)"
    )
    prep_parser.add_argument(
        "--min-visibility",
        type=float,
        default=0.3,
        help="Minimum box visibility in tile (default: 0.3)"
    )
    prep_parser.add_argument(
        "--verbose", "-v",
        action="store_true",
        help="Enable verbose output"
    )
    prep_parser.set_defaults(func=cmd_prep)

    # train command
    train_parser = subparsers.add_parser(
        "train",
        help="Train a grid square detection model"
    )
    train_parser.add_argument(
        "--data-config", "-d",
        required=True,
        help="Path to data.yaml configuration file"
    )
    train_parser.add_argument(
        "--output-dir", "-o",
        required=True,
        help="Output directory for training results"
    )
    train_parser.add_argument(
        "--base-model",
        default="yolov8n.pt",
        help="Base model to fine-tune (default: yolov8n.pt)"
    )
    train_parser.add_argument(
        "--epochs",
        type=int,
        default=100,
        help="Number of training epochs (default: 100)"
    )
    train_parser.add_argument(
        "--batch-size",
        type=int,
        default=16,
        help="Batch size (default: 16)"
    )
    train_parser.add_argument(
        "--image-size",
        type=int,
        default=1024,
        help="Input image size (default: 1024)"
    )
    train_parser.add_argument(
        "--device",
        help="Device to use (cpu, cuda, mps)"
    )
    train_parser.add_argument(
        "--freeze",
        type=int,
        default=0,
        help="Number of backbone layers to freeze (default: 0)"
    )
    train_parser.add_argument(
        "--lr0",
        type=float,
        default=0.01,
        help="Initial learning rate (default: 0.01)"
    )
    train_parser.add_argument(
        "--lrf",
        type=float,
        default=0.01,
        help="Final learning rate factor (default: 0.01)"
    )
    train_parser.add_argument(
        "--patience",
        type=int,
        default=50,
        help="Early stopping patience (default: 50)"
    )
    train_parser.add_argument(
        "--verbose", "-v",
        action="store_true",
        help="Enable verbose output"
    )
    train_parser.set_defaults(func=cmd_train)

    # predict command
    predict_parser = subparsers.add_parser(
        "predict",
        help="Run inference to detect grid squares in atlas images"
    )
    predict_parser.add_argument(
        "--model", "-m",
        required=True,
        help="Path to trained model weights"
    )
    predict_parser.add_argument(
        "--input", "-i",
        required=True,
        help="Input MRC file or directory"
    )
    predict_parser.add_argument(
        "--output-dir", "-o",
        required=True,
        help="Output directory for predictions"
    )
    predict_parser.add_argument(
        "--conf",
        type=float,
        default=0.25,
        help="Confidence threshold (default: 0.25)"
    )
    predict_parser.add_argument(
        "--iou",
        type=float,
        default=0.45,
        help="IoU threshold for NMS (default: 0.45)"
    )
    predict_parser.add_argument(
        "--tile-size",
        type=int,
        default=1024,
        help="Size of tiles in pixels (default: 1024, 0 for no tiling)"
    )
    predict_parser.add_argument(
        "--overlap",
        type=float,
        default=0.2,
        help="Overlap between tiles (default: 0.2)"
    )
    predict_parser.add_argument(
        "--device",
        help="Device to use (cpu, cuda, mps)"
    )
    predict_parser.add_argument(
        "--create-annotations",
        action="store_true",
        help="Create annotation JSON file from predictions"
    )
    predict_parser.add_argument(
        "--verbose", "-v",
        action="store_true",
        help="Enable verbose output"
    )
    predict_parser.set_defaults(func=cmd_predict)

    # init command (replaces create-mask)
    init_parser = subparsers.add_parser(
        "init",
        help="Create template annotation files for manual annotation"
    )
    init_parser.add_argument(
        "--input", "-i",
        required=True,
        help="Input MRC file or directory"
    )
    init_parser.add_argument(
        "--output", "-o",
        help="Output JSON file (only for single file input)"
    )
    init_parser.add_argument(
        "--verbose", "-v",
        action="store_true",
        help="Enable verbose output"
    )
    init_parser.set_defaults(func=cmd_init)

    # export command
    export_parser = subparsers.add_parser(
        "export",
        help="Export detections to CSV or filtered JSON"
    )
    export_parser.add_argument(
        "--input", "-i",
        required=True,
        help="Input detection JSON file"
    )
    export_parser.add_argument(
        "--output", "-o",
        required=True,
        help="Output file path"
    )
    export_parser.add_argument(
        "--format", "-f",
        choices=["csv", "json"],
        default="csv",
        help="Export format (default: csv)"
    )
    export_parser.add_argument(
        "--include-bad",
        action="store_true",
        help="Include bad_square detections in export"
    )
    export_parser.add_argument(
        "--verbose", "-v",
        action="store_true",
        help="Enable verbose output"
    )
    export_parser.set_defaults(func=cmd_export)

    # filter command
    filter_parser = subparsers.add_parser(
        "filter",
        help="Filter detections by millable zone circle"
    )
    filter_parser.add_argument(
        "--input", "-i",
        required=True,
        help="Input detection JSON file"
    )
    filter_parser.add_argument(
        "--output", "-o",
        required=True,
        help="Output detection JSON file"
    )
    filter_parser.add_argument(
        "--center-x",
        type=float,
        required=True,
        help="Grid center X coordinate"
    )
    filter_parser.add_argument(
        "--center-y",
        type=float,
        required=True,
        help="Grid center Y coordinate"
    )
    filter_parser.add_argument(
        "--radius",
        type=float,
        required=True,
        help="Millable zone radius"
    )
    filter_parser.add_argument(
        "--verbose", "-v",
        action="store_true",
        help="Enable verbose output"
    )
    filter_parser.set_defaults(func=cmd_filter)

    # Parse arguments
    args = parser.parse_args()

    if args.command is None:
        parser.print_help()
        return 0

    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
