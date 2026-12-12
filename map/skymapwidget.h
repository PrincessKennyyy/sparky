#ifndef SKYMAPWIDGET_H
#define SKYMAPWIDGET_H

#include <QWidget>

class QWebEngineView;

class SkyMapWidget final : public QWidget
{
public:
    explicit SkyMapWidget(QWidget *parent = nullptr);
    ~SkyMapWidget() override = default;

private:
    QWebEngineView *m_webView = nullptr;
};

#endif // SKYMAPWIDGET_H
