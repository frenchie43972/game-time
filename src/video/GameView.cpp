#include "GameView.h"

#include "GameController.h"
#include "GameSettingsController.h"
#include "InputController.h"

#include <QQuickWindow>
#include <QRunnable>
#include <QSGSimpleTextureNode>
#include <QSGTextureProvider>

#include <cmath>

// Holds the current frame's texture for both the view's own node and any
// ShaderEffect (picture filter) that uses the view as its source.
class FrameTextureProvider : public QSGTextureProvider {
public:
    ~FrameTextureProvider() override { delete m_texture; }
    QSGTexture *texture() const override { return m_texture; }
    void setTexture(QSGTexture *texture)
    {
        delete m_texture;
        m_texture = texture;
        emit textureChanged();
    }

private:
    QSGTexture *m_texture = nullptr;
};

GameView::GameView(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    setFlag(ItemIsFocusScope);
    setActiveFocusOnTab(false); // Tab is the fast-forward key, not focus navigation

    GameController *controller = GameController::instance();
    connect(controller->session(), &gt::EmulationSession::frameReady, this, [this] {
        updateContent(GameController::instance()->session()->currentFrame().size()); // size or aspect may change
        update();
    });
    connect(GameSettingsController::instance(), &GameSettingsController::effectiveChanged, this,
            [this] { updateContent(m_frameSize); });
}

GameView::~GameView()
{
    delete m_provider; // normally already handed to the render thread by releaseResources()
}

void GameView::setDrawFrame(bool draw)
{
    if (draw == m_drawFrame)
        return;
    m_drawFrame = draw;
    emit drawFrameChanged();
    update();
}

QSGTextureProvider *GameView::textureProvider() const
{
    if (!m_provider)
        m_provider = new FrameTextureProvider;
    return m_provider;
}

void GameView::releaseResources()
{
    if (m_provider && window()) {
        FrameTextureProvider *provider = m_provider;
        window()->scheduleRenderJob(QRunnable::create([provider] { delete provider; }),
                                    QQuickWindow::BeforeSynchronizingStage);
        m_provider = nullptr;
    }
}

QSGNode *GameView::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    auto *node = static_cast<QSGSimpleTextureNode *>(oldNode);
    textureProvider(); // make sure it exists

    QImage frame;
    if (GameController::instance()->session()->takeFrame(frame, m_serial)) {
        if (!node) {
            node = new QSGSimpleTextureNode;
            node->setOwnsTexture(false); // the provider owns it
            node->setFiltering(QSGTexture::Nearest); // crisp pixels
        }
        QSGTexture *texture = window()->createTextureFromImage(frame);
        texture->setFiltering(QSGTexture::Nearest);
        m_provider->setTexture(texture); // deletes the previous one
        node->setTexture(texture);
    }

    if (node && node->texture())
        node->setRect(m_drawFrame ? m_contentRect : QRectF());
    return node;
}

void GameView::updateContent(QSize frameSize)
{
    const QRectF rect = targetRect(frameSize);
    if (frameSize == m_frameSize && rect == m_contentRect)
        return;
    m_frameSize = frameSize;
    m_contentRect = rect;
    emit contentChanged();
    update();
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
    switch (GameSettingsController::instance()->effectiveScaleMode()) {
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
    default: // Stretch
        break;
    }

    const qreal x = std::round((areaW - w) / 2);
    const qreal y = std::round((areaH - h) / 2);
    return QRectF(x / dpr, y / dpr, w / dpr, h / dpr);
}

void GameView::keyPressEvent(QKeyEvent *event)
{
    if (!InputController::instance()->handleKey(event, true))
        event->ignore();
}

void GameView::keyReleaseEvent(QKeyEvent *event)
{
    if (!InputController::instance()->handleKey(event, false))
        event->ignore();
}

void GameView::focusOutEvent(QFocusEvent *event)
{
    InputController::instance()->releaseKeyboard(); // no stuck buttons after Alt+Tab
    QQuickItem::focusOutEvent(event);
}

void GameView::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    updateContent(m_frameSize);
}
