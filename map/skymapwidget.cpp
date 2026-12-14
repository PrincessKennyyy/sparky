#include "skymapwidget.h"
#include "mapbridge.h"

#include <QDebug>
#include <QUrl>
#include <QVBoxLayout>
#include <QWebChannel>
#include <QWebEnginePage>
#include <QWebEngineSettings>
#include <QWebEngineView>

SkyMapWidget::SkyMapWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("skyMapWidget");
    setMinimumSize(400, 400);

    // -------------------------------------------------
    // WebEngine
    // -------------------------------------------------

    m_webView = new QWebEngineView(this);

    m_webView->setMinimumSize(400, 400);

    auto *layout = new QVBoxLayout(this);

    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    layout->addWidget(m_webView);

    // -------------------------------------------------
    // Allow local HTML to access remote resources
    // -------------------------------------------------

    m_webView->page()->settings()->setAttribute(
        QWebEngineSettings::LocalContentCanAccessRemoteUrls,
        true
        );

    // -------------------------------------------------
    // Qt WebChannel and MapBridge
    // -------------------------------------------------

    m_bridge = new MapBridge(this);
    m_webChannel = new QWebChannel(this);

    m_webChannel->registerObject(
        QStringLiteral("mapBridge"),
        m_bridge
        );

    m_webView->page()->setWebChannel(m_webChannel);

    qDebug() << "WebChannel installed:"
             << (m_webView->page()->webChannel() == m_webChannel);

    // -------------------------------------------------
    // Forward WebChannel signals
    // -------------------------------------------------

    connect(
        m_bridge,
        &MapBridge::webChannelReady,
        this,
        &SkyMapWidget::webChannelReady
        );

    connect(
        m_bridge,
        &MapBridge::mapInitialized,
        this,
        &SkyMapWidget::mapInitialized
        );

    // -------------------------------------------------
    // Receive sky position and FOV
    // -------------------------------------------------

    connect(
        m_bridge,
        &MapBridge::skyPositionSelected,
        this,
        [this](
            double ra,
            double dec,
            double fovWidth,
            double fovHeight
            ) {

            m_lastSelectedRa = ra;
            m_lastSelectedDec = dec;

            m_lastFovWidth = fovWidth;
            m_lastFovHeight = fovHeight;

            // Aladin Lite occupies the entire WebEngine view.
            // Its logical pixel dimensions correspond to the
            // dimensions used by Aladin's internal view.

            const int viewWidth = m_webView->width();
            const int viewHeight = m_webView->height();

            qInfo() << "SkyMapWidget stored selection:"
                    << "RA =" << m_lastSelectedRa
                    << "Dec =" << m_lastSelectedDec
                    << "FOV width =" << m_lastFovWidth
                    << "FOV height =" << m_lastFovHeight
                    << "Viewport width =" << viewWidth
                    << "Viewport height =" << viewHeight;

            // Preserve compatibility with existing UI connections.

            emit skyPositionSelected(
                ra,
                dec
                );

            // Send all parameters required for the
            // scale-dependent SIMBAD search.

            emit skyPositionWithFovSelected(
                ra,
                dec,
                fovWidth,
                fovHeight,
                viewWidth,
                viewHeight
                );
        }
        );

    // -------------------------------------------------
    // Catalog object selection
    // -------------------------------------------------

    connect(
        m_bridge,
        &MapBridge::catalogObjectSelected,
        this,
        &SkyMapWidget::catalogObjectSelected
        );

    // -------------------------------------------------
    // Page loading diagnostics
    // -------------------------------------------------

    connect(
        m_webView,
        &QWebEngineView::loadFinished,
        this,
        [](bool success) {
            qDebug() << "Map HTML loaded:" << success;
        }
        );

    // -------------------------------------------------
    // Load HTML from Qt Resources
    // -------------------------------------------------

    m_webView->setUrl(
        QUrl("qrc:/web/map.html")
        );
}