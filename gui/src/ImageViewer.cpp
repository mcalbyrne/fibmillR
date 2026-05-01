#include "ImageViewer.h"
#include <QDebug>
#include <QtMath>
#include <QFile>
#include <QProcess>
#include <QTemporaryFile>
#include <QStandardPaths>
#include <QDir>
#include <QCoreApplication>
#include <QRegularExpression>

ImageViewer::ImageViewer(QWidget *parent)
    : QWidget(parent)
    , m_pixmapDirty(true)
    , m_pixelSize(0.0)
    , m_gridCenter(2048, 2048)
    , m_gridEdgeRadius(1500)
    , m_millableRadius(0)
    , m_gridRotation(0.0)
    , m_gridOffset(0, 0)
    , m_localRotation(false)
    , m_isDragging(false)
    , m_dragMode(SelectSquareMode)
    , m_showOverlay(true)
    , m_zoom(1.0)
    , m_pan(0, 0)
    , m_isPanning(false)
    , m_isDrawing(false)
    , m_mode(ViewMode)
    , m_interactionMode(SelectSquareMode)
    , m_brushSize(20)
    , m_brushColor(Qt::white)
    , m_isEraser(false)
    , m_hoveredSquare(-1)
    , m_templateCenter1(0, 0)
    , m_templateCenter2(0, 0)
    , m_templateSize(200)
    , m_templateRotation(0.0)
    , m_gridFinderActive(false)
    , m_draggedTemplate(0)
    , m_dragStartAngle(0.0)
    , m_dragStartSize(0.0)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(400, 300);

    // Set dark background
    QPalette pal = palette();
    pal.setColor(QPalette::Window, QColor(30, 30, 30));
    setAutoFillBackground(true);
    setPalette(pal);

    updateCursor();
}

ImageViewer::~ImageViewer()
{
}

bool ImageViewer::loadImage(const QString &filepath)
{
    QImage img(filepath);
    if (img.isNull()) {
        qWarning() << "Failed to load image:" << filepath;
        return false;
    }

    setImage(img);
    emit imageLoaded(filepath);
    return true;
}

bool ImageViewer::loadMRCImage(const QString &filepath)
{
    // Use Python to convert MRC to PNG and extract pixel size
    QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    QString tempPng = tempDir + "/fibmillr_temp_" + QString::number(QCoreApplication::applicationPid()) + ".png";

    // Find Python executable
    QString appDir = QCoreApplication::applicationDirPath();
    QString pythonPath = appDir + "/../fibmillr_env/bin/python";
    if (!QFile::exists(pythonPath)) {
        pythonPath = "python3";
    }

    // Python script to convert MRC to PNG and output pixel size
    // MRC voxel size is stored in header.cella (cell dimensions in Angstroms)
    // Pixel size = cella.x / nx (cell dimension / number of pixels)
    QString script = QString(
        "import sys; import mrcfile; import numpy as np; from PIL import Image; "
        "mrc = mrcfile.open('%1', permissive=True); "
        "data = mrc.data.copy(); "
        "data = data[0] if data.ndim == 3 else data; "
        "h, w = data.shape; "
        "pixel_size = float(mrc.header.cella.x) / w if (hasattr(mrc.header, 'cella') and mrc.header.cella.x > 0 and w > 0) else 0.0; "
        "print(f'PIXEL_SIZE:{pixel_size}'); "
        "p1, p99 = np.percentile(data, [1, 99]); "
        "data = np.clip((data - p1) / (p99 - p1 + 1e-6) * 255, 0, 255).astype(np.uint8); "
        "Image.fromarray(data).save('%2')"
    ).arg(filepath).arg(tempPng);

    QProcess process;
    process.start(pythonPath, QStringList() << "-c" << script);
    process.waitForFinished(30000);  // 30 second timeout

    if (process.exitCode() != 0) {
        qWarning() << "Failed to convert MRC file:" << process.readAllStandardError();
        return false;
    }

    // Parse pixel size from stdout
    QString output = process.readAllStandardOutput();
    m_pixelSize = 0.0;
    QRegularExpression rx("PIXEL_SIZE:([0-9.]+)");
    QRegularExpressionMatch match = rx.match(output);
    if (match.hasMatch()) {
        m_pixelSize = match.captured(1).toDouble();
        qDebug() << "MRC pixel size:" << m_pixelSize << "Angstroms";
    }

    // Load the converted PNG
    bool result = loadImage(tempPng);

    // Clean up temp file
    QFile::remove(tempPng);

    if (result) {
        emit imageLoaded(filepath);
        if (m_pixelSize > 0) {
            emit pixelSizeLoaded(m_pixelSize);
        }
    }

    return result;
}

int ImageViewer::mmToPixels(double mm) const
{
    if (m_pixelSize <= 0) {
        return 0;  // Unknown pixel size
    }
    // mm to Angstroms: 1 mm = 10,000,000 Angstroms
    double angstroms = mm * 10000000.0;
    return static_cast<int>(angstroms / m_pixelSize);
}

double ImageViewer::pixelsToMm(int pixels) const
{
    if (m_pixelSize <= 0) {
        return 0.0;  // Unknown pixel size
    }
    // Angstroms to mm: 1 Angstrom = 0.0000001 mm
    double angstroms = pixels * m_pixelSize;
    return angstroms / 10000000.0;
}

void ImageViewer::setImage(const QImage &image)
{
    m_image = image;
    m_pixmapDirty = true;

    // Set default grid center to image center
    m_gridCenter = QPoint(image.width() / 2, image.height() / 2);

    // Reset view to fit
    fitToWindow();

    update();
}

void ImageViewer::clearImage()
{
    m_image = QImage();
    m_mask = QImage();
    m_pixmapDirty = true;
    update();
}

void ImageViewer::createEmptyMask()
{
    if (m_image.isNull()) {
        return;
    }

    m_mask = QImage(m_image.size(), QImage::Format_ARGB32);
    m_mask.fill(Qt::transparent);
}

bool ImageViewer::loadMask(const QString &filepath)
{
    QImage mask(filepath);
    if (mask.isNull()) {
        qWarning() << "Failed to load mask:" << filepath;
        return false;
    }

    // Convert to ARGB32 with white as the mask color
    m_mask = QImage(mask.size(), QImage::Format_ARGB32);
    m_mask.fill(Qt::transparent);

    for (int y = 0; y < mask.height(); ++y) {
        for (int x = 0; x < mask.width(); ++x) {
            QRgb pixel = mask.pixel(x, y);
            if (qGray(pixel) > 127) {
                m_mask.setPixel(x, y, qRgba(255, 255, 255, 180));
            }
        }
    }

    update();
    return true;
}

bool ImageViewer::saveMask(const QString &filepath)
{
    if (m_mask.isNull()) {
        return false;
    }

    // Convert to grayscale PNG
    QImage grayscale(m_mask.size(), QImage::Format_Grayscale8);
    grayscale.fill(Qt::black);

    for (int y = 0; y < m_mask.height(); ++y) {
        for (int x = 0; x < m_mask.width(); ++x) {
            QRgb pixel = m_mask.pixel(x, y);
            if (qAlpha(pixel) > 0) {
                grayscale.setPixel(x, y, qRgb(255, 255, 255));
            }
        }
    }

    return grayscale.save(filepath, "PNG");
}

void ImageViewer::clearMask()
{
    if (!m_mask.isNull()) {
        m_mask.fill(Qt::transparent);
        emit maskModified();
        update();
    }
}

QImage ImageViewer::getMask() const
{
    return m_mask;
}

void ImageViewer::setMask(const QImage &mask)
{
    m_mask = mask;
    update();
}

// Grid square operations
void ImageViewer::setSquares(const QVector<QRectF> &boxes, const QVector<bool> &selections)
{
    m_squares = boxes;
    m_selections = selections;

    // Ensure selections vector matches boxes size
    while (m_selections.size() < m_squares.size()) {
        m_selections.append(false);
    }

    update();
}

void ImageViewer::clearSquares()
{
    m_squares.clear();
    m_selections.clear();
    update();
}

int ImageViewer::getSelectedSquareCount() const
{
    int count = 0;
    for (bool sel : m_selections) {
        if (sel) count++;
    }
    return count;
}

void ImageViewer::toggleSquareSelection(int index)
{
    if (index >= 0 && index < m_selections.size()) {
        m_selections[index] = !m_selections[index];
        emit selectionChanged();
        update();
    }
}

void ImageViewer::selectAllSquaresInRadius()
{
    for (int i = 0; i < m_squares.size(); ++i) {
        if (isInMillableZone(m_squares[i])) {
            m_selections[i] = true;
        }
    }
    emit selectionChanged();
    update();
}

void ImageViewer::deselectAllSquares()
{
    for (int i = 0; i < m_selections.size(); ++i) {
        m_selections[i] = false;
    }
    emit selectionChanged();
    update();
}

void ImageViewer::invertSelection()
{
    for (int i = 0; i < m_selections.size(); ++i) {
        m_selections[i] = !m_selections[i];
    }
    emit selectionChanged();
    update();
}

// Grid geometry
void ImageViewer::setGridCenter(int x, int y)
{
    m_gridCenter = QPoint(x, y);
    update();
}

void ImageViewer::setGridEdgeRadius(int radius)
{
    m_gridEdgeRadius = radius;
    update();
}

void ImageViewer::setMillableRadius(int radius)
{
    m_millableRadius = radius;
    update();
}

void ImageViewer::setGridRotation(double degrees)
{
    m_gridRotation = degrees;
    update();
}

void ImageViewer::setGridOffset(int offsetX, int offsetY)
{
    m_gridOffset = QPoint(offsetX, offsetY);
    update();
}

void ImageViewer::setOverlayPolygons(const QVector<QVector<QPointF>> &polygons,
                                      const QVector<float> &confidences)
{
    m_overlayPolygons = polygons;
    m_overlayConfidences = confidences;
    update();
}

void ImageViewer::setOverlayBoxes(const QVector<QRectF> &boxes,
                                   const QVector<int> &classIds,
                                   const QVector<float> &confidences)
{
    m_overlayBoxes = boxes;
    m_overlayClassIds = classIds;
    m_overlayBoxConfidences = confidences;
    update();
}

void ImageViewer::clearOverlay()
{
    m_overlayPolygons.clear();
    m_overlayConfidences.clear();
    m_overlayBoxes.clear();
    m_overlayClassIds.clear();
    m_overlayBoxConfidences.clear();
    update();
}

void ImageViewer::setShowOverlay(bool show)
{
    m_showOverlay = show;
    update();
}

void ImageViewer::setMode(Mode mode)
{
    m_mode = mode;
    updateCursor();

    if (mode == PaintMode && m_mask.isNull() && !m_image.isNull()) {
        createEmptyMask();
    }

    update();
}

void ImageViewer::setInteractionMode(InteractionMode imode)
{
    m_interactionMode = imode;
    updateCursor();
}

void ImageViewer::setBrushSize(int size)
{
    m_brushSize = qBound(1, size, 200);
    updateCursor();
}

void ImageViewer::setBrushColor(const QColor &color)
{
    m_brushColor = color;
}

void ImageViewer::setEraser(bool eraser)
{
    m_isEraser = eraser;
    updateCursor();
}

void ImageViewer::zoomIn()
{
    m_zoom = qMin(m_zoom * ZOOM_STEP, MAX_ZOOM);
    m_pixmapDirty = true;
    emit zoomChanged(m_zoom);
    update();
}

void ImageViewer::zoomOut()
{
    m_zoom = qMax(m_zoom / ZOOM_STEP, MIN_ZOOM);
    m_pixmapDirty = true;
    emit zoomChanged(m_zoom);
    update();
}

void ImageViewer::fitToWindow()
{
    if (m_image.isNull()) {
        return;
    }

    double scaleX = static_cast<double>(width()) / m_image.width();
    double scaleY = static_cast<double>(height()) / m_image.height();
    m_zoom = qMin(scaleX, scaleY) * 0.95;
    m_zoom = qBound(MIN_ZOOM, m_zoom, MAX_ZOOM);

    // Center the image
    m_pan = QPointF(0, 0);

    m_pixmapDirty = true;
    emit zoomChanged(m_zoom);
    update();
}

void ImageViewer::resetView()
{
    m_zoom = 1.0;
    m_pan = QPointF(0, 0);
    m_pixmapDirty = true;
    emit zoomChanged(m_zoom);
    update();
}

void ImageViewer::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);

    // Fill background
    painter.fillRect(rect(), palette().window());

    if (m_image.isNull()) {
        // Draw placeholder text
        painter.setPen(Qt::gray);
        painter.drawText(rect(), Qt::AlignCenter, "No image loaded");
        return;
    }

    // Render layers
    renderImage(painter);

    if (m_mode == PaintMode) {
        renderMask(painter);
    }

    if (m_mode == SelectionMode) {
        renderGridGeometry(painter);
        renderSquares(painter);
    }

    if (m_mode == OverlayMode) {
        renderOverlay(painter);
    }

    // Draw grid finder templates and preview
    if (m_gridFinderActive) {
        renderGridFinder(painter);
    }

    // Draw crosshair in paint mode
    if (m_mode == PaintMode) {
        renderCrosshair(painter);
    }
}

void ImageViewer::mousePressEvent(QMouseEvent *event)
{
    m_lastMousePos = event->pos();

    if (event->button() == Qt::MiddleButton ||
        (event->button() == Qt::LeftButton && event->modifiers() & Qt::ControlModifier)) {
        // Start panning
        m_isPanning = true;
        setCursor(Qt::ClosedHandCursor);
    }
    else if (event->button() == Qt::LeftButton && m_mode == PaintMode) {
        // Start drawing
        m_isDrawing = true;
        m_lastDrawPos = widgetToImage(event->pos());
        drawOnMask(m_lastDrawPos);
    }
    else if (event->button() == Qt::LeftButton && m_gridFinderActive) {
        // Grid finder mode - check what we're clicking on
        QPointF imagePos = widgetToImageF(event->pos());
        int hit = hitTestGridFinder(imagePos);
        if (hit > 0) {
            m_draggedTemplate = hit;
            m_templateDragStart = imagePos;
            if (hit == 3) {
                // Rotation - store starting angle
                QPointF midpoint = (m_templateCenter1 + m_templateCenter2) / 2.0;
                m_dragStartAngle = qAtan2(imagePos.y() - midpoint.y(),
                                          imagePos.x() - midpoint.x()) * 180.0 / M_PI;
            } else if (hit == 4) {
                // Resize - store starting size
                m_dragStartSize = m_templateSize;
            }
            setCursor(Qt::ClosedHandCursor);
        }
    }
    else if (event->button() == Qt::LeftButton && m_mode == SelectionMode) {
        QPointF imagePos = widgetToImageF(event->pos());

        if (m_interactionMode == SetCenterMode) {
            // Set grid center
            m_gridCenter = imagePos.toPoint();
            emit gridCenterSet(m_gridCenter.x(), m_gridCenter.y());
            update();
        } else {
            // Check if clicking on overlay elements first
            InteractionMode hitMode = hitTestOverlay(imagePos);
            if (hitMode != SelectSquareMode) {
                // Start dragging overlay element
                m_isDragging = true;
                m_dragMode = hitMode;
                if (hitMode == DragCenterMode) {
                    setCursor(Qt::ClosedHandCursor);
                } else {
                    setCursor(Qt::SizeAllCursor);
                }
            } else {
                // Toggle square selection
                int index = findSquareAt(imagePos);
                if (index >= 0) {
                    toggleSquareSelection(index);
                    emit squareClicked(index);
                }
            }
        }
    }
}

void ImageViewer::mouseMoveEvent(QMouseEvent *event)
{
    QPoint imagePos = widgetToImage(event->pos());
    emit mouseMoved(imagePos);

    if (m_isPanning) {
        QPointF delta = event->pos() - m_lastMousePos;
        m_pan += delta / m_zoom;
        m_lastMousePos = event->pos();
        update();
    }
    else if (m_draggedTemplate > 0 && m_gridFinderActive) {
        // Grid finder dragging
        QPointF imgPosF = widgetToImageF(event->pos());

        if (m_draggedTemplate == 1) {
            // Drag template 1
            m_templateCenter1 = imgPosF;
        }
        else if (m_draggedTemplate == 2) {
            // Drag template 2
            m_templateCenter2 = imgPosF;
        }
        else if (m_draggedTemplate == 3) {
            // Rotation - rotate both templates around midpoint
            QPointF midpoint = (m_templateCenter1 + m_templateCenter2) / 2.0;
            double currentAngle = qAtan2(imgPosF.y() - midpoint.y(),
                                         imgPosF.x() - midpoint.x()) * 180.0 / M_PI;
            double deltaAngle = currentAngle - m_dragStartAngle;
            m_templateRotation += deltaAngle;
            m_dragStartAngle = currentAngle;

            // Also rotate the template centers around midpoint
            double rad = deltaAngle * M_PI / 180.0;
            double cosA = qCos(rad);
            double sinA = qSin(rad);

            QPointF d1 = m_templateCenter1 - midpoint;
            m_templateCenter1 = midpoint + QPointF(d1.x() * cosA - d1.y() * sinA,
                                                    d1.x() * sinA + d1.y() * cosA);

            QPointF d2 = m_templateCenter2 - midpoint;
            m_templateCenter2 = midpoint + QPointF(d2.x() * cosA - d2.y() * sinA,
                                                    d2.x() * sinA + d2.y() * cosA);
        }
        else if (m_draggedTemplate == 4) {
            // Resize - use drag distance from start point
            // Moving right/down increases size, left/up decreases
            double dx = imgPosF.x() - m_templateDragStart.x();
            double dy = imgPosF.y() - m_templateDragStart.y();
            // Use diagonal movement (average of x and y) for intuitive resizing
            double dragDelta = (dx + dy) / 2.0;
            m_templateSize = qBound(50.0, m_dragStartSize + dragDelta, 1000.0);
        }

        emit gridFinderChanged();
        update();
    }
    else if (m_isDragging && m_mode == SelectionMode) {
        QPointF imgPosF = widgetToImageF(event->pos());

        if (m_dragMode == DragCenterMode) {
            // Drag grid center
            m_gridCenter = imgPosF.toPoint();
            emit gridCenterSet(m_gridCenter.x(), m_gridCenter.y());
        }
        else if (m_dragMode == DragMillableMode) {
            // Drag millable radius - calculate distance from center
            double dx = imgPosF.x() - m_gridCenter.x();
            double dy = imgPosF.y() - m_gridCenter.y();
            int newRadius = static_cast<int>(qSqrt(dx * dx + dy * dy));
            m_millableRadius = qBound(100, newRadius, 5000);
            emit millableRadiusChanged(m_millableRadius);
        }
        else if (m_dragMode == DragGridEdgeMode) {
            // Drag grid edge radius
            double dx = imgPosF.x() - m_gridCenter.x();
            double dy = imgPosF.y() - m_gridCenter.y();
            int newRadius = static_cast<int>(qSqrt(dx * dx + dy * dy));
            m_gridEdgeRadius = qBound(100, newRadius, 5000);
            emit gridEdgeRadiusChanged(m_gridEdgeRadius);
        }
        update();
    }
    else if (m_isDrawing && m_mode == PaintMode) {
        QPoint currentPos = widgetToImage(event->pos());
        drawLine(m_lastDrawPos, currentPos);
        m_lastDrawPos = currentPos;
    }
    else if (m_mode == SelectionMode) {
        // Update hover state and cursor based on what we're hovering over
        QPointF imgPosF = widgetToImageF(event->pos());

        // Check for overlay hover
        InteractionMode hitMode = hitTestOverlay(imgPosF);
        if (hitMode == DragCenterMode) {
            setCursor(Qt::OpenHandCursor);
        } else if (hitMode == DragMillableMode || hitMode == DragGridEdgeMode) {
            setCursor(Qt::SizeAllCursor);
        } else {
            setCursor(Qt::ArrowCursor);
        }

        int newHovered = findSquareAt(imgPosF);
        if (newHovered != m_hoveredSquare) {
            m_hoveredSquare = newHovered;
            update();
        }
    }
    else {
        update();  // Update for crosshair
    }
}

void ImageViewer::mouseReleaseEvent(QMouseEvent *event)
{
    Q_UNUSED(event);

    if (m_isPanning) {
        m_isPanning = false;
        updateCursor();
    }

    if (m_draggedTemplate > 0) {
        m_draggedTemplate = 0;
        setCursor(Qt::ArrowCursor);
    }

    if (m_isDragging) {
        m_isDragging = false;
        setCursor(Qt::ArrowCursor);
    }

    if (m_isDrawing) {
        m_isDrawing = false;
        emit maskModified();
    }
}

void ImageViewer::wheelEvent(QWheelEvent *event)
{
    // Get position before zoom
    QPointF posBeforeZoom = widgetToImageF(event->position());

    // Adjust zoom
    double delta = event->angleDelta().y();
    if (delta > 0) {
        m_zoom = qMin(m_zoom * ZOOM_STEP, MAX_ZOOM);
    } else {
        m_zoom = qMax(m_zoom / ZOOM_STEP, MIN_ZOOM);
    }

    // Adjust pan to keep mouse position stable
    QPointF posAfterZoom = widgetToImageF(event->position());
    m_pan += posAfterZoom - posBeforeZoom;

    m_pixmapDirty = true;
    emit zoomChanged(m_zoom);
    update();
}

void ImageViewer::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
        case Qt::Key_Plus:
        case Qt::Key_Equal:
            zoomIn();
            break;
        case Qt::Key_Minus:
            zoomOut();
            break;
        case Qt::Key_0:
            resetView();
            break;
        case Qt::Key_F:
            fitToWindow();
            break;
        case Qt::Key_BracketLeft:
            setBrushSize(m_brushSize - 5);
            break;
        case Qt::Key_BracketRight:
            setBrushSize(m_brushSize + 5);
            break;
        case Qt::Key_E:
            setEraser(!m_isEraser);
            break;
        default:
            QWidget::keyPressEvent(event);
    }
}

void ImageViewer::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    m_pixmapDirty = true;
}

QPoint ImageViewer::widgetToImage(const QPoint &widgetPos) const
{
    return widgetToImageF(QPointF(widgetPos)).toPoint();
}

QPoint ImageViewer::imageToWidget(const QPoint &imagePos) const
{
    return imageToWidgetF(QPointF(imagePos)).toPoint();
}

QPointF ImageViewer::widgetToImageF(const QPointF &widgetPos) const
{
    if (m_image.isNull()) {
        return widgetPos;
    }

    QPointF center(width() / 2.0, height() / 2.0);
    QPointF offset = (widgetPos - center) / m_zoom;

    QPointF imageCenter(m_image.width() / 2.0, m_image.height() / 2.0);
    return imageCenter + offset - m_pan;
}

QPointF ImageViewer::imageToWidgetF(const QPointF &imagePos) const
{
    if (m_image.isNull()) {
        return imagePos;
    }

    QPointF imageCenter(m_image.width() / 2.0, m_image.height() / 2.0);
    QPointF offset = (imagePos - imageCenter + m_pan) * m_zoom;

    QPointF center(width() / 2.0, height() / 2.0);
    return center + offset;
}

void ImageViewer::drawOnMask(const QPoint &pos)
{
    if (m_mask.isNull()) {
        return;
    }

    QPainter painter(&m_mask);
    painter.setRenderHint(QPainter::Antialiasing);

    if (m_isEraser) {
        painter.setCompositionMode(QPainter::CompositionMode_Clear);
        painter.setBrush(Qt::transparent);
    } else {
        painter.setBrush(QColor(255, 255, 255, 180));
    }

    painter.setPen(Qt::NoPen);
    painter.drawEllipse(pos, m_brushSize / 2, m_brushSize / 2);

    update();
}

void ImageViewer::drawLine(const QPoint &from, const QPoint &to)
{
    if (m_mask.isNull()) {
        return;
    }

    // Bresenham-style interpolation
    int dx = qAbs(to.x() - from.x());
    int dy = qAbs(to.y() - from.y());
    int steps = qMax(dx, dy);

    if (steps == 0) {
        drawOnMask(from);
        return;
    }

    for (int i = 0; i <= steps; ++i) {
        float t = static_cast<float>(i) / steps;
        int x = from.x() + static_cast<int>(t * (to.x() - from.x()));
        int y = from.y() + static_cast<int>(t * (to.y() - from.y()));
        drawOnMask(QPoint(x, y));
    }
}

void ImageViewer::updateCursor()
{
    if (m_mode == PaintMode) {
        // Create circular cursor
        int size = qMax(static_cast<int>(m_brushSize * m_zoom), 4);
        QPixmap cursorPixmap(size + 2, size + 2);
        cursorPixmap.fill(Qt::transparent);

        QPainter painter(&cursorPixmap);
        painter.setRenderHint(QPainter::Antialiasing);

        if (m_isEraser) {
            painter.setPen(QPen(Qt::red, 1));
        } else {
            painter.setPen(QPen(Qt::white, 1));
        }
        painter.drawEllipse(1, 1, size, size);

        setCursor(QCursor(cursorPixmap));
    } else if (m_mode == SelectionMode && m_interactionMode == SetCenterMode) {
        setCursor(Qt::CrossCursor);
    } else {
        setCursor(Qt::ArrowCursor);
    }
}

int ImageViewer::findSquareAt(const QPointF &imagePos) const
{
    // Apply inverse offset first
    double unoffsetX = imagePos.x() - m_gridOffset.x();
    double unoffsetY = imagePos.y() - m_gridOffset.y();

    double radians = -m_gridRotation * M_PI / 180.0;  // Negative for inverse
    double cosA = qCos(radians);
    double sinA = qSin(radians);

    if (m_localRotation) {
        // Local rotation: each square rotates around its own center
        // For hit testing, transform click position into each square's local space
        for (int i = 0; i < m_squares.size(); ++i) {
            const QRectF &box = m_squares[i];
            QPointF center = box.center();

            // Transform click position relative to square center
            double dx = unoffsetX - center.x();
            double dy = unoffsetY - center.y();

            // Apply inverse rotation around square's center
            double localX = dx * cosA - dy * sinA;
            double localY = dx * sinA + dy * cosA;

            // Check if unrotated point is inside unrotated square bounds
            double half = box.width() / 2.0;
            if (qAbs(localX) <= half && qAbs(localY) <= half) {
                return i;
            }
        }
    } else {
        // Global rotation: rotate around grid center
        double dx = unoffsetX - m_gridCenter.x();
        double dy = unoffsetY - m_gridCenter.y();
        double unrotX = m_gridCenter.x() + dx * cosA - dy * sinA;
        double unrotY = m_gridCenter.y() + dx * sinA + dy * cosA;

        QPointF originalPos(unrotX, unrotY);

        for (int i = 0; i < m_squares.size(); ++i) {
            if (m_squares[i].contains(originalPos)) {
                return i;
            }
        }
    }
    return -1;
}

bool ImageViewer::isInMillableZone(const QRectF &rect) const
{
    // Calculate distance from square center to grid center
    // (before any transformation - we check original positions)
    QPointF center = rect.center();
    double dx = center.x() - m_gridCenter.x();
    double dy = center.y() - m_gridCenter.y();
    double dist = qSqrt(dx * dx + dy * dy);
    // Millable zone is INSIDE the millable radius (green circle)
    // If no millable radius set, use grid edge radius
    if (m_millableRadius > 0) {
        return dist <= m_millableRadius;
    }
    return dist <= m_gridEdgeRadius;
}

ImageViewer::InteractionMode ImageViewer::hitTestOverlay(const QPointF &imagePos) const
{
    // Check distance from grid center
    double dx = imagePos.x() - m_gridCenter.x();
    double dy = imagePos.y() - m_gridCenter.y();
    double dist = qSqrt(dx * dx + dy * dy);

    // Hit tolerance in image pixels (adjusted for zoom)
    double tolerance = 15.0 / m_zoom;

    // Check center handle (highest priority)
    if (dist < tolerance) {
        return DragCenterMode;
    }

    // Check millable radius circle (green)
    if (m_millableRadius > 0) {
        double millableDiff = qAbs(dist - m_millableRadius);
        if (millableDiff < tolerance) {
            return DragMillableMode;
        }
    }

    // Check grid edge circle (orange)
    double gridEdgeDiff = qAbs(dist - m_gridEdgeRadius);
    if (gridEdgeDiff < tolerance) {
        return DragGridEdgeMode;
    }

    return SelectSquareMode;  // No overlay hit
}

void ImageViewer::renderImage(QPainter &painter)
{
    // Calculate destination rect
    double scaledWidth = m_image.width() * m_zoom;
    double scaledHeight = m_image.height() * m_zoom;

    QPointF topLeft = imageToWidgetF(QPointF(0, 0));
    QRectF destRect(topLeft.x(), topLeft.y(), scaledWidth, scaledHeight);

    painter.drawImage(destRect, m_image);
}

void ImageViewer::renderMask(QPainter &painter)
{
    if (m_mask.isNull() || m_mode != PaintMode) {
        return;
    }

    painter.setOpacity(0.5);

    double scaledWidth = m_mask.width() * m_zoom;
    double scaledHeight = m_mask.height() * m_zoom;

    QPointF topLeft = imageToWidgetF(QPointF(0, 0));
    QRectF destRect(topLeft.x(), topLeft.y(), scaledWidth, scaledHeight);

    painter.drawImage(destRect, m_mask);
    painter.setOpacity(1.0);
}

void ImageViewer::renderOverlay(QPainter &painter)
{
    if (!m_showOverlay) {
        return;
    }

    // Render polygon-based overlays (legacy)
    if (!m_overlayPolygons.isEmpty()) {
        painter.setOpacity(0.6);

        for (int i = 0; i < m_overlayPolygons.size(); ++i) {
            const QVector<QPointF> &polygon = m_overlayPolygons[i];
            float confidence = (i < m_overlayConfidences.size()) ? m_overlayConfidences[i] : 1.0f;

            // Color based on confidence (green = high, yellow = medium, red = low)
            QColor fillColor;
            if (confidence > 0.7) {
                fillColor = QColor(0, 255, 0, 100);
            } else if (confidence > 0.4) {
                fillColor = QColor(255, 255, 0, 100);
            } else {
                fillColor = QColor(255, 0, 0, 100);
            }

            // Convert to widget coordinates
            QPolygonF widgetPolygon;
            for (const QPointF &pt : polygon) {
                widgetPolygon << imageToWidgetF(pt);
            }

            painter.setBrush(fillColor);
            painter.setPen(QPen(fillColor.darker(), 2));
            painter.drawPolygon(widgetPolygon);
        }

        painter.setOpacity(1.0);
    }

    // Render box-based overlays as circles (only good squares)
    if (!m_overlayBoxes.isEmpty()) {
        for (int i = 0; i < m_overlayBoxes.size(); ++i) {
            const QRectF &box = m_overlayBoxes[i];
            int classId = (i < m_overlayClassIds.size()) ? m_overlayClassIds[i] : 0;
            float confidence = (i < m_overlayBoxConfidences.size()) ? m_overlayBoxConfidences[i] : 1.0f;

            // Only show good squares (classId == 0)
            if (classId != 0) {
                continue;
            }

            QColor color = QColor(0, 200, 0);  // Green for good

            // Convert center to widget coordinates and calculate radius
            QPointF centerImg = box.center();
            QPointF centerWidget = imageToWidgetF(centerImg);
            double radiusImg = qMin(box.width(), box.height()) / 2.0;
            double radiusWidget = radiusImg * m_zoom;

            // Draw circle
            painter.setPen(QPen(color, 2));
            painter.setBrush(QColor(color.red(), color.green(), color.blue(), 50));
            painter.drawEllipse(centerWidget, radiusWidget, radiusWidget);

            // Draw label
            QString label = QString::number(confidence, 'f', 2);

            painter.setPen(Qt::white);
            QFont font = painter.font();
            font.setPointSize(9);
            painter.setFont(font);
            painter.drawText(centerWidget + QPointF(-20, -radiusWidget - 5), label);
        }
    }
}

void ImageViewer::renderSquares(QPainter &painter)
{
    double radians = m_gridRotation * M_PI / 180.0;
    double cosA = qCos(radians);
    double sinA = qSin(radians);

    for (int i = 0; i < m_squares.size(); ++i) {
        const QRectF &box = m_squares[i];
        bool selected = (i < m_selections.size()) ? m_selections[i] : false;
        bool hovered = (i == m_hoveredSquare);
        bool inZone = isInMillableZone(box);

        QPolygonF widgetPolygon;

        if (m_localRotation) {
            // Local rotation: rotate each square around its own center
            QPointF center = box.center();
            double half = box.width() / 2.0;
            QPointF offsets[4] = {
                QPointF(-half, -half),
                QPointF(half, -half),
                QPointF(half, half),
                QPointF(-half, half)
            };

            for (int j = 0; j < 4; ++j) {
                double rx = offsets[j].x() * cosA - offsets[j].y() * sinA;
                double ry = offsets[j].x() * sinA + offsets[j].y() * cosA;
                QPointF corner = center + QPointF(rx, ry) + QPointF(m_gridOffset);
                widgetPolygon << imageToWidgetF(corner);
            }
        } else {
            // Global rotation: rotate around grid center
            QPointF corners[4] = {
                box.topLeft(),
                box.topRight(),
                box.bottomRight(),
                box.bottomLeft()
            };

            for (int j = 0; j < 4; ++j) {
                double dx = corners[j].x() - m_gridCenter.x();
                double dy = corners[j].y() - m_gridCenter.y();
                double rotX = m_gridCenter.x() + dx * cosA - dy * sinA;
                double rotY = m_gridCenter.y() + dx * sinA + dy * cosA;
                rotX += m_gridOffset.x();
                rotY += m_gridOffset.y();
                widgetPolygon << imageToWidgetF(QPointF(rotX, rotY));
            }
        }

        // Color based on selection state
        QColor color;
        if (selected) {
            color = QColor(0, 200, 0);  // Green for selected (good)
        } else {
            color = QColor(200, 0, 0);  // Red for unselected (bad)
        }

        // Dim if outside millable zone
        if (!inZone) {
            color = color.darker(150);
        }

        // Highlight on hover
        int penWidth = hovered ? 3 : 2;

        // Draw rotated box
        painter.setPen(QPen(color, penWidth));
        painter.setBrush(QColor(color.red(), color.green(), color.blue(), 40));
        painter.drawPolygon(widgetPolygon);
    }
}

void ImageViewer::renderGridGeometry(QPainter &painter)
{
    // Draw grid center point - make it a draggable handle
    QPointF centerWidget = imageToWidgetF(QPointF(m_gridCenter));

    // Draw center crosshair (red)
    painter.setPen(QPen(Qt::red, 3));
    painter.drawLine(centerWidget.x() - 15, centerWidget.y(),
                    centerWidget.x() + 15, centerWidget.y());
    painter.drawLine(centerWidget.x(), centerWidget.y() - 15,
                    centerWidget.x(), centerWidget.y() + 15);
    // Draw center drag handle circle
    painter.setBrush(QColor(255, 0, 0, 100));
    painter.drawEllipse(centerWidget, 12, 12);

    // Draw grid edge circle (orange - edge of grid)
    double gridEdgeRadiusWidget = m_gridEdgeRadius * m_zoom;
    painter.setPen(QPen(QColor(255, 150, 0), 3));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(centerWidget, gridEdgeRadiusWidget, gridEdgeRadiusWidget);

    // Draw millable zone circle (green) if set
    // Squares inside this circle are millable
    if (m_millableRadius > 0) {
        double millableRadiusWidget = m_millableRadius * m_zoom;
        painter.setPen(QPen(QColor(0, 200, 0), 3));
        painter.drawEllipse(centerWidget, millableRadiusWidget, millableRadiusWidget);
    }
}

void ImageViewer::renderCrosshair(QPainter &painter)
{
    QPoint mousePos = mapFromGlobal(QCursor::pos());
    if (!rect().contains(mousePos)) {
        return;
    }

    painter.setPen(QPen(Qt::white, 1, Qt::DashLine));

    // Horizontal line
    painter.drawLine(0, mousePos.y(), width(), mousePos.y());

    // Vertical line
    painter.drawLine(mousePos.x(), 0, mousePos.x(), height());
}

// Grid Finder Methods

void ImageViewer::setGridFinderActive(bool active)
{
    m_gridFinderActive = active;
    if (active && m_image.isNull() == false) {
        // Initialize template squares near center if not already set
        if (m_templateCenter1.isNull() || m_templateCenter2.isNull()) {
            resetTemplateSquares();
        }
    }
    update();
}

void ImageViewer::resetTemplateSquares()
{
    if (m_image.isNull()) {
        return;
    }

    // Place templates near center, side by side
    double cx = m_image.width() / 2.0;
    double cy = m_image.height() / 2.0;
    m_templateSize = 200;
    m_templateRotation = 0.0;
    m_templateCenter1 = QPointF(cx - m_templateSize, cy);
    m_templateCenter2 = QPointF(cx + m_templateSize, cy);
    emit gridFinderChanged();
    update();
}

QRectF ImageViewer::getTemplateRect(int index) const
{
    QPointF center = (index == 1) ? m_templateCenter1 : m_templateCenter2;
    double half = m_templateSize / 2.0;
    return QRectF(center.x() - half, center.y() - half, m_templateSize, m_templateSize);
}

int ImageViewer::hitTestGridFinder(const QPointF &imagePos) const
{
    if (!m_gridFinderActive) {
        return 0;
    }

    double tolerance = 15.0 / m_zoom;

    // Check rotation handle first (midpoint of connecting line)
    QPointF midpoint = (m_templateCenter1 + m_templateCenter2) / 2.0;
    double distToMid = qSqrt(qPow(imagePos.x() - midpoint.x(), 2) +
                             qPow(imagePos.y() - midpoint.y(), 2));
    if (distToMid < tolerance * 2) {
        return 3;  // Rotation handle
    }

    // Check resize handles (corners of both templates - rotated)
    double half = m_templateSize / 2.0;
    double radians = m_templateRotation * M_PI / 180.0;
    double cosA = qCos(radians);
    double sinA = qSin(radians);

    QPointF offsets[4] = {
        QPointF(-half, -half),
        QPointF(half, -half),
        QPointF(half, half),
        QPointF(-half, half)
    };

    for (int i = 0; i < 4; ++i) {
        // Apply rotation to corner offset
        double rx = offsets[i].x() * cosA - offsets[i].y() * sinA;
        double ry = offsets[i].x() * sinA + offsets[i].y() * cosA;
        QPointF rotatedOffset(rx, ry);

        QPointF corner1 = m_templateCenter1 + rotatedOffset;
        QPointF corner2 = m_templateCenter2 + rotatedOffset;

        double d1 = qSqrt(qPow(imagePos.x() - corner1.x(), 2) +
                          qPow(imagePos.y() - corner1.y(), 2));
        double d2 = qSqrt(qPow(imagePos.x() - corner2.x(), 2) +
                          qPow(imagePos.y() - corner2.y(), 2));
        if (d1 < tolerance || d2 < tolerance) {
            return 4;  // Resize handle
        }
    }

    // Check template centers (for dragging)
    double dist1 = qSqrt(qPow(imagePos.x() - m_templateCenter1.x(), 2) +
                         qPow(imagePos.y() - m_templateCenter1.y(), 2));
    double dist2 = qSqrt(qPow(imagePos.x() - m_templateCenter2.x(), 2) +
                         qPow(imagePos.y() - m_templateCenter2.y(), 2));

    if (dist1 < m_templateSize / 2.0) {
        return 1;  // Template 1
    }
    if (dist2 < m_templateSize / 2.0) {
        return 2;  // Template 2
    }

    return 0;  // No hit
}

void ImageViewer::renderGridFinder(QPainter &painter)
{
    if (!m_gridFinderActive) {
        return;
    }

    double half = m_templateSize / 2.0;

    // Template rotation (user-adjustable via rotation handle)
    double templateRadians = m_templateRotation * M_PI / 180.0;
    double tCosA = qCos(templateRadians);
    double tSinA = qSin(templateRadians);

    // Helper to get rotated corners around a center
    auto getRotatedCorners = [&](const QPointF &center) -> QPolygonF {
        QPointF corners[4] = {
            QPointF(-half, -half),
            QPointF(half, -half),
            QPointF(half, half),
            QPointF(-half, half)
        };
        QPolygonF poly;
        for (int i = 0; i < 4; ++i) {
            double rx = corners[i].x() * tCosA - corners[i].y() * tSinA;
            double ry = corners[i].x() * tSinA + corners[i].y() * tCosA;
            poly << imageToWidgetF(center + QPointF(rx, ry));
        }
        return poly;
    };

    // Draw real-time grid preview first (behind templates)
    // Each square rotated around its own center by the template rotation
    QVector<QRectF> previewSquares = generateGridFromTemplates();

    painter.setOpacity(0.3);
    painter.setPen(QPen(QColor(150, 150, 150), 1, Qt::DashLine));
    painter.setBrush(Qt::NoBrush);

    for (const QRectF &sq : previewSquares) {
        QPointF sqCenter = sq.center();
        QPolygonF poly = getRotatedCorners(sqCenter);
        painter.drawPolygon(poly);
    }
    painter.setOpacity(1.0);

    // Get rotated template 1 corners
    QPolygonF poly1 = getRotatedCorners(m_templateCenter1);

    // Draw template 1 (cyan)
    painter.setPen(QPen(QColor(0, 255, 255), 3));
    painter.setBrush(QColor(0, 255, 255, 50));
    painter.drawPolygon(poly1);

    // Draw "1" label
    QPointF label1Pos = imageToWidgetF(m_templateCenter1);
    painter.setPen(Qt::white);
    QFont font = painter.font();
    font.setPointSize(14);
    font.setBold(true);
    painter.setFont(font);
    painter.drawText(label1Pos + QPointF(-5, 5), "1");

    // Get rotated template 2 corners
    QPolygonF poly2 = getRotatedCorners(m_templateCenter2);

    // Draw template 2 (magenta)
    painter.setPen(QPen(QColor(255, 0, 255), 3));
    painter.setBrush(QColor(255, 0, 255, 50));
    painter.drawPolygon(poly2);

    // Draw "2" label
    QPointF label2Pos = imageToWidgetF(m_templateCenter2);
    painter.drawText(label2Pos + QPointF(-5, 5), "2");

    // Draw connecting line (yellow dashed)
    QPointF c1Widget = imageToWidgetF(m_templateCenter1);
    QPointF c2Widget = imageToWidgetF(m_templateCenter2);
    painter.setPen(QPen(QColor(255, 255, 0), 2, Qt::DashLine));
    painter.drawLine(c1Widget, c2Widget);

    // Draw rotation handle (yellow circle at midpoint)
    QPointF midWidget = (c1Widget + c2Widget) / 2.0;
    painter.setPen(QPen(QColor(255, 255, 0), 2));
    painter.setBrush(QColor(255, 255, 0, 150));
    painter.drawEllipse(midWidget, 10, 10);

    // Draw resize handles (white squares at corners of template 1)
    painter.setPen(QPen(Qt::white, 1));
    painter.setBrush(QColor(255, 255, 255, 200));
    for (int i = 0; i < poly1.size(); ++i) {
        painter.drawRect(QRectF(poly1[i].x() - 5, poly1[i].y() - 5, 10, 10));
    }
}

QVector<QRectF> ImageViewer::generateGridFromTemplates() const
{
    QVector<QRectF> squares;

    if (!m_gridFinderActive || m_image.isNull()) {
        return squares;
    }

    // Calculate grid vector from template centers
    QPointF gridVec = m_templateCenter2 - m_templateCenter1;
    double spacing = qSqrt(gridVec.x() * gridVec.x() + gridVec.y() * gridVec.y());

    if (spacing < 10) {
        return squares;  // Templates too close together
    }

    // Normalize grid vector
    QPointF unitVec = gridVec / spacing;

    // Perpendicular vector for rows
    QPointF perpVec(-unitVec.y(), unitVec.x());

    // Use grid edge radius as the boundary
    double maxRadius = m_gridEdgeRadius > 0 ? m_gridEdgeRadius : qMin(m_image.width(), m_image.height()) / 2.0;

    // Calculate how many squares we need in each direction
    int numSteps = static_cast<int>(maxRadius / spacing) + 2;

    // Generate grid centered on template 1
    for (int i = -numSteps; i <= numSteps; ++i) {
        for (int j = -numSteps; j <= numSteps; ++j) {
            QPointF center = m_templateCenter1 +
                             unitVec * (i * spacing) +
                             perpVec * (j * spacing);

            // Check if center is within grid edge radius from grid center
            double dx = center.x() - m_gridCenter.x();
            double dy = center.y() - m_gridCenter.y();
            double dist = qSqrt(dx * dx + dy * dy);

            if (dist <= maxRadius) {
                // Also check if within image bounds
                if (center.x() >= 0 && center.x() < m_image.width() &&
                    center.y() >= 0 && center.y() < m_image.height()) {
                    double half = m_templateSize / 2.0;
                    squares.append(QRectF(center.x() - half, center.y() - half,
                                          m_templateSize, m_templateSize));
                }
            }
        }
    }

    return squares;
}

double ImageViewer::getGridAngleFromTemplates() const
{
    QPointF gridVec = m_templateCenter2 - m_templateCenter1;
    return qAtan2(gridVec.y(), gridVec.x()) * 180.0 / M_PI;
}
