
#include "skymapwidget.h"

#include <QFile>
#include <QIODevice>
#include <QDebug>
#include <QUrl>
#include <QVBoxLayout>
#include <QWebEngineView>

SkyMapWidget::SkyMapWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("skyMapWidget");
    setMinimumSize(400, 400);

    // Создаём WebEngine
    m_webView = new QWebEngineView(this);
    m_webView->setMinimumSize(400, 400);

    // Компоновка
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    layout->addWidget(m_webView);

    // -------------------------------------------------
    // Загружаем HTML из встроенных ресурсов Qt
    // -------------------------------------------------

    QFile htmlFile(":/web/map.html");

    if (!htmlFile.open(QIODevice::ReadOnly)) {

        const QString errorMessage =
            htmlFile.errorString();

        qWarning() << "Failed to open embedded map.html:"
                   << errorMessage;

        const QString errorHtml = QStringLiteral(R"HTML(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <style>
        body {
            background: #050914;
            color: #e5e7eb;
            font-family: Arial, sans-serif;
            padding: 24px;
        }

        h2 {
            color: #f87171;
        }
    </style>
</head>
<body>
    <h2>Map resource loading failed</h2>
    <p>%1</p>
</body>
</html>
)HTML").arg(errorMessage.toHtmlEscaped());

        m_webView->setHtml(errorHtml);
        return;
    }

    const QString html =
        QString::fromUtf8(htmlFile.readAll());

    htmlFile.close();

    // -------------------------------------------------
    // Загружаем HTML с базовым URL CDN
    // -------------------------------------------------

    m_webView->setHtml(
        html,
        QUrl("https://cdn.jsdelivr.net/npm/aladin-lite@3.9.4/")
        );
}