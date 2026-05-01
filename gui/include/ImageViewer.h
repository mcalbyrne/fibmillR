#ifndef IMAGEVIEWER_H
#define IMAGEVIEWER_H

#include <QWidget>
#include <QImage>
#include <QPixmap>
#include <QPoint>
#include <QVector>
#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QRectF>

/**
 * @brief Custom widget for displaying and interacting with atlas images
 *
 * Features:
 * - Zoom and pan with mouse wheel and drag
 * - Selection mode for clicking to select grid squares
 * - Overlay mode for showing detection results
 * - Grid center and millable zone circle display
 * - High-performance rendering for large images
 */
class ImageViewer : public QWidget
{
    Q_OBJECT

public:
    enum Mode {
        ViewMode,       // Just viewing, pan/zoom only
        PaintMode,      // Drawing on mask (legacy)
        OverlayMode,    // Viewing with detection overlay
        SelectionMode   // Selecting grid squares
    };

    enum InteractionMode {
        SelectSquareMode,   // Click squares to toggle selection
        SetCenterMode,      // Click to set grid center
        DragCenterMode,     // Drag grid center
        DragMillableMode,   // Drag millable radius circle
        DragGridEdgeMode,   // Drag grid edge circle
        GridFinderMode      // Grid finder template manipulation
    };

    explicit ImageViewer(QWidget *parent = nullptr);
    ~ImageViewer();

    // Image loading
    bool loadImage(const QString &filepath);
    bool loadMRCImage(const QString &filepath);
    void setImage(const QImage &image);
    void clearImage();

    // Image info
    int getImageWidth() const { return m_image.width(); }
    int getImageHeight() const { return m_image.height(); }
    double getPixelSize() const { return m_pixelSize; }  // In Angstroms
    void setPixelSize(double angstroms) { m_pixelSize = angstroms; }

    // Convert mm to pixels using current pixel size
    int mmToPixels(double mm) const;
    double pixelsToMm(int pixels) const;

    // Mask operations (legacy - kept for compatibility)
    void createEmptyMask();
    bool loadMask(const QString &filepath);
    bool saveMask(const QString &filepath);
    void clearMask();
    QImage getMask() const;
    void setMask(const QImage &mask);

    // Grid square operations
    void setSquares(const QVector<QRectF> &boxes, const QVector<bool> &selections);
    void clearSquares();
    QVector<QRectF> getSquares() const { return m_squares; }
    QVector<bool> getSelections() const { return m_selections; }
    int getTotalSquareCount() const { return m_squares.size(); }
    int getSelectedSquareCount() const;

    void toggleSquareSelection(int index);
    void selectAllSquaresInRadius();
    void deselectAllSquares();
    void invertSelection();

    // Grid geometry
    void setGridCenter(int x, int y);
    QPoint getGridCenter() const { return m_gridCenter; }
    void setGridEdgeRadius(int radius);
    int getGridEdgeRadius() const { return m_gridEdgeRadius; }
    void setMillableRadius(int radius);
    int getMillableRadius() const { return m_millableRadius; }
    void setGridRotation(double degrees);
    double getGridRotation() const { return m_gridRotation; }
    void setGridOffset(int offsetX, int offsetY);
    QPoint getGridOffset() const { return m_gridOffset; }
    void setLocalRotation(bool local) { m_localRotation = local; }
    bool isLocalRotation() const { return m_localRotation; }

    // Returns true if the square's center lies inside the millable circle
    // (or, if no millable radius is set, inside the grid-edge radius).
    bool isInMillableZone(const QRectF &rect) const;

    // Overlay operations - polygon based (legacy)
    void setOverlayPolygons(const QVector<QVector<QPointF>> &polygons,
                           const QVector<float> &confidences);

    // Overlay operations - bounding box based
    void setOverlayBoxes(const QVector<QRectF> &boxes,
                        const QVector<int> &classIds,
                        const QVector<float> &confidences);
    void clearOverlay();
    void setShowOverlay(bool show);

    // Mode and settings
    void setMode(Mode mode);
    Mode mode() const { return m_mode; }

    void setInteractionMode(InteractionMode imode);
    InteractionMode interactionMode() const { return m_interactionMode; }

    // Grid finder operations
    void setGridFinderActive(bool active);
    bool isGridFinderActive() const { return m_gridFinderActive; }
    void resetTemplateSquares();
    QVector<QRectF> generateGridFromTemplates() const;
    QVector<QRectF> generateGridForApply() const;  // Returns un-rotated positions for apply
    double getTemplateRotation() const { return m_templateRotation; }
    double getGridAngleFromTemplates() const;

    void setBrushSize(int size);
    int brushSize() const { return m_brushSize; }

    void setBrushColor(const QColor &color);
    void setEraser(bool eraser);
    bool isEraser() const { return m_isEraser; }

    // View control
    void zoomIn();
    void zoomOut();
    void fitToWindow();
    void resetView();
    double zoomLevel() const { return m_zoom; }

signals:
    void imageLoaded(const QString &filepath);
    void pixelSizeLoaded(double angstroms);
    void maskModified();
    void zoomChanged(double zoom);
    void mouseMoved(const QPoint &imagePos);
    void squareClicked(int index);
    void gridCenterSet(int x, int y);
    void gridEdgeRadiusChanged(int radius);
    void millableRadiusChanged(int radius);
    void selectionChanged();
    void gridFinderChanged();
    void templateSquaresApplied(int count);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    // Coordinate conversion
    QPoint widgetToImage(const QPoint &widgetPos) const;
    QPoint imageToWidget(const QPoint &imagePos) const;
    QPointF widgetToImageF(const QPointF &widgetPos) const;
    QPointF imageToWidgetF(const QPointF &imagePos) const;

    // Drawing helpers
    void drawOnMask(const QPoint &pos);
    void drawLine(const QPoint &from, const QPoint &to);
    void updateCursor();

    // Hit testing
    int findSquareAt(const QPointF &imagePos) const;
    InteractionMode hitTestOverlay(const QPointF &imagePos) const;
    int hitTestGridFinder(const QPointF &imagePos) const;  // 0=none, 1=sq1, 2=sq2, 3=rotation, 4=resize

    // Rendering
    void renderImage(QPainter &painter);
    void renderMask(QPainter &painter);
    void renderOverlay(QPainter &painter);
    void renderSquares(QPainter &painter);
    void renderGridGeometry(QPainter &painter);
    void renderCrosshair(QPainter &painter);
    void renderGridFinder(QPainter &painter);
    QRectF getTemplateRect(int index) const;  // Get rotated template rectangle (1 or 2)

    // Image data
    QImage m_image;
    QImage m_mask;
    QPixmap m_cachedPixmap;
    bool m_pixmapDirty;
    double m_pixelSize;  // Pixel size in Angstroms (0 if unknown)

    // Grid square data
    QVector<QRectF> m_squares;
    QVector<bool> m_selections;
    QPoint m_gridCenter;
    int m_gridEdgeRadius;   // Outer radius - edge of grid (orange circle)
    int m_millableRadius;   // Inner radius - millable zone (green circle)
    double m_gridRotation;  // Rotation in degrees
    QPoint m_gridOffset;    // X/Y offset for fine-tuning
    bool m_localRotation;   // If true, rotate each square around its own center

    // Dragging state
    bool m_isDragging;
    InteractionMode m_dragMode;

    // Overlay data - polygon based
    QVector<QVector<QPointF>> m_overlayPolygons;
    QVector<float> m_overlayConfidences;

    // Overlay data - box based
    QVector<QRectF> m_overlayBoxes;
    QVector<int> m_overlayClassIds;
    QVector<float> m_overlayBoxConfidences;
    bool m_showOverlay;

    // View state
    double m_zoom;
    QPointF m_pan;      // Pan offset in image coordinates
    QPoint m_lastMousePos;
    bool m_isPanning;
    bool m_isDrawing;

    // Drawing state
    Mode m_mode;
    InteractionMode m_interactionMode;
    int m_brushSize;
    QColor m_brushColor;
    bool m_isEraser;
    QPoint m_lastDrawPos;

    // Hover state
    int m_hoveredSquare;

    // Grid finder state
    QPointF m_templateCenter1;      // Center of template 1
    QPointF m_templateCenter2;      // Center of template 2
    double m_templateSize;          // Size of both squares (linked)
    double m_templateRotation;      // Rotation of both squares in degrees (linked)
    bool m_gridFinderActive;
    int m_draggedTemplate;          // 0=none, 1=sq1, 2=sq2, 3=rotation, 4=resize
    QPointF m_templateDragStart;
    double m_dragStartAngle;        // For rotation dragging
    double m_dragStartSize;         // For resize dragging

    // Constants
    static constexpr double MIN_ZOOM = 0.1;
    static constexpr double MAX_ZOOM = 10.0;
    static constexpr double ZOOM_STEP = 1.2;
};

#endif // IMAGEVIEWER_H
