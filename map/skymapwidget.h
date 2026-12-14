#ifndef SKYMAPWIDGET_H
#define SKYMAPWIDGET_H

#include <QWidget>
#include <QString>

class QWebEngineView;
class QWebChannel;
class MapBridge;

class SkyMapWidget final : public QWidget
{
    Q_OBJECT

public:
    explicit SkyMapWidget(QWidget *parent = nullptr);
    ~SkyMapWidget() override = default;

signals:
    // Координаты произвольной выбранной точки.
    // Сохраняем для совместимости с MainWindow.
    void skyPositionSelected(double ra, double dec);

    // Расширенная информация о выбранной точке:
    // координаты, FOV и размеры области карты в пикселях.
    void skyPositionWithFovSelected(
        double ra,
        double dec,
        double fovWidth,
        double fovHeight,
        int viewWidth,
        int viewHeight
        );

    void webChannelReady();
    void mapInitialized();

    void catalogObjectSelected(
        const QString &name,
        double ra,
        double dec
        );

private:
    QWebEngineView *m_webView = nullptr;
    QWebChannel *m_webChannel = nullptr;
    MapBridge *m_bridge = nullptr;

    // Последние выбранные координаты.
    double m_lastSelectedRa = 0.0;
    double m_lastSelectedDec = 0.0;

    // Размеры поля зрения в градусах.
    double m_lastFovWidth = 0.0;
    double m_lastFovHeight = 0.0;
};

#endif // SKYMAPWIDGET_H