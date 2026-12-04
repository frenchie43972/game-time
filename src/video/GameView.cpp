#include "GameView.h"

#include "GameController.h"

#include <QQuickWindow>
#include <QSGSimpleTextureNode>

#include <cmath>

GameView::GameView(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    setFlag(ItemIsFocusScope);
    setActiveFocusOnTab(false); // Tab is the fast-forward key, not focus navigation

    GameController *controller = GameController::instance();
    connect(controller->session(), &gt::EmulationSession::frameReady, this, &QQuickItem::update);
    connect(controller, &GameController::scaleModeChanged, this, &QQuickItem::update);
}

QSGNode *GameView::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    auto *node = static_cast<QSGSimpleTextureNode *>(oldNode);

    QImage frame;
    if (GameController::instance()->session()->takeFrame(frame, m_serial)) {
        if (!node) {
            node = new QSGSimpleTextureNode;
            node->setOwnsTexture(true);
            node->setFiltering(QSGTexture::Nearest); // crisp pixels
        }
        // The node owns its texture, so setTexture() also deletes the previous one.
        node->setTexture(window()->createTextureFromImage(frame));
        m_frameSize = frame.size();
    }

    if (node && node->texture())
        node->setRect(targetRect(m_frameSize));
    return node;
}

QRectF GameView::targetRect(QSize frameSize) const
{
    if (frameSize.isEmpty())
        return {};

    // Work in physical pixels so integer scaling stays exact on high-DPI displays.
    const qreal dpr = window() ? window()->effectiveDevicePixelRatio() : 1.0;
    const qreal areaW = width() * dpr;
    const qreal areaH = height() * dpr;

    double aspect = GameController::instance()->session()->aspectRatio();
    if (aspect <= 0.0)
        aspect = double(frameSize.width()) / frameSize.height();

    qreal w = areaW;
    qreal h = areaH;
    switch (GameController::instance()->scaleMode()) {
    case GameController::Integer: {
        int k = int(areaH / frameSize.height());
        while (k >= 1 && k * frameSize.height() * aspect > areaW)
            --k;
        if (k >= 1) {
            h = k * frameSize.height();
            w = std::round(h * aspect);
            break;
        }
        [[fallthrough]]; // window smaller than 1x: fit instead
    }
    case GameController::Fit:
        h = areaH;
        w = h * aspect;
        if (w > areaW) {
            w = areaW;
            h = w / aspect;
        }
        w = std::round(w);
        h = std::round(h);
        break;
    case GameController::Stretch:
        break;
    }

    const qreal x = std::round((areaW - w) / 2);
    const qreal y = std::round((areaH - h) / 2);
    return QRectF(x / dpr, y / dpr, w / dpr, h / dpr);
}

void GameView::keyPressEvent(QKeyEvent *event)
{
    if (!GameController::instance()->handleKey(event, true))
        event->ignore();
}

void GameView::keyReleaseEvent(QKeyEvent *event)
{
    if (!GameController::instance()->handleKey(event, false))
        event->ignore();
}

void GameView::focusOutEvent(QFocusEvent *event)
{
    GameController::instance()->releaseAllKeys(); // no stuck buttons after Alt+Tab
    QQuickItem::focusOutEvent(event);
}

void GameView::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    update();
}
