#pragma once

#include <QImage>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

class FrameTextureProvider;

// Shows the running game's video and forwards keyboard input to the Input controller.
// Frames are uploaded as a texture and drawn with nearest-neighbour filtering,
// scaled per the game's effective scaling mode (integer / fit / stretch).
//
// It's also a texture provider, so a ShaderEffect can take the raw frame as its
// source (picture filters); set drawFrame to false while one is shown.
class GameView : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QRectF contentRect READ contentRect NOTIFY contentChanged)
    Q_PROPERTY(QSize frameSize READ frameSize NOTIFY contentChanged)
    Q_PROPERTY(bool drawFrame READ drawFrame WRITE setDrawFrame NOTIFY drawFrameChanged)

public:
    explicit GameView(QQuickItem *parent = nullptr);
    ~GameView() override;

    QRectF contentRect() const { return m_contentRect; }
    QSize frameSize() const { return m_frameSize; }
    bool drawFrame() const { return m_drawFrame; }
    void setDrawFrame(bool draw);

    bool isTextureProvider() const override { return true; }
    QSGTextureProvider *textureProvider() const override;

signals:
    void contentChanged();
    void drawFrameChanged();

protected:
    void releaseResources() override;
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;

private:
    QRectF targetRect(QSize frameSize) const;

    void updateContent(QSize frameSize);

    quint64 m_serial = 0;
    QSize m_frameSize;
    QRectF m_contentRect;
    bool m_drawFrame = true;
    mutable FrameTextureProvider *m_provider = nullptr; // render thread

};
