"""
Basic tests for FibmillR pipeline components.
"""

import numpy as np
import pytest
import tempfile
from pathlib import Path


def test_import():
    """Test that the package can be imported."""
    import fibmillR
    assert hasattr(fibmillR, '__version__')


def test_io_normalize():
    """Test atlas image normalization."""
    from fibmillR.io import normalize_atlas

    # Create test image with outliers
    image = np.random.randn(100, 100).astype(np.float32) * 1000
    image[0, 0] = -10000  # Outlier
    image[99, 99] = 10000  # Outlier

    normalized = normalize_atlas(image)

    assert normalized.min() >= 0.0
    assert normalized.max() <= 1.0
    assert normalized.dtype == np.float32


def test_polygon_conversion():
    """Test polygon to YOLO format conversion."""
    from fibmillR.io import polygon_to_yolo_seg, yolo_seg_to_polygon

    # Test polygon
    polygon = [[100, 100], [200, 100], [200, 200], [100, 200]]
    image_width = 1000
    image_height = 1000

    # Convert to YOLO format
    yolo_str = polygon_to_yolo_seg(polygon, image_width, image_height)

    # Convert back
    recovered = yolo_seg_to_polygon(yolo_str, image_width, image_height)

    # Check round-trip
    for orig, rec in zip(polygon, recovered):
        assert abs(orig[0] - rec[0]) < 0.01
        assert abs(orig[1] - rec[1]) < 0.01


def test_tiler_initialization():
    """Test AtlasTiler initialization."""
    from fibmillR.dataset import AtlasTiler

    tiler = AtlasTiler(tile_size=512, overlap=0.1)

    assert tiler.tile_size == 512
    assert tiler.overlap == 0.1
    assert tiler.stride == int(512 * 0.9)


def test_mask_to_polygons():
    """Test mask to polygon conversion."""
    from fibmillR.io import mask_to_polygons

    # Create test mask with a rectangle
    mask = np.zeros((100, 100), dtype=np.uint8)
    mask[20:80, 20:80] = 1

    polygons = mask_to_polygons(mask, min_area=50)

    assert len(polygons) == 1
    assert len(polygons[0]) >= 4  # At least 4 points for a rectangle


def test_engine_initialization():
    """Test MillableRegionEngine initialization."""
    from fibmillR.engine import MillableRegionEngine

    engine = MillableRegionEngine()

    assert engine.model is None
    assert engine.model_path is None


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
