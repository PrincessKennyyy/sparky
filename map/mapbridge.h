#ifndef MAPBRIDGE_H
#define MAPBRIDGE_H

#include <QObject>
#include <QString>

class MapBridge final : public QObject
{
    Q_OBJECT

public:
    explicit MapBridge(QObject *parent = nullptr);

public slots:
    void notifyWebChannelReady();
    void notifyMapInitialized();

    void reportSkyPosition(
        double ra,
        double dec,
        double fovWidth,
        double fovHeight
        );

    void reportCatalogObject(
        const QString &name,
        double ra,
        double dec
        );

signals:
    void webChannelReady();
    void mapInitialized();

    void skyPositionSelected(
        double ra,
        double dec,
        double fovWidth,
        double fovHeight
        );

    void catalogObjectSelected(
        const QString &name,
        double ra,
        double dec
        );
};

#endif // MAPBRIDGE_H
