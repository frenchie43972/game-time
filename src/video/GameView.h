#pragma once

#include <QImage>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

// Shows the running game's video and forwards keyboard input to GameController.
// Frames are uploaded as a texture and drawn with nearest-neighbour filtering,
// scaled per GameController::scaleMode (integer / fit / stretch).
class GameView : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

public:
    explicit GameView(QQuickItem *parent = nullptr);

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;

private:
    QRectF targetRect(QSize frameSize) const;

    quint64 m_serial = 0;
    QSize m_frameSize;
};
