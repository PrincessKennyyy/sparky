
#include "mapbridge.h"

#include <QDebug>
#include <cmath>

MapBridge::MapBridge(QObject *parent)
    : QObject(parent)
{
}

void MapBridge::notifyWebChannelReady()
{
    emit webChannelReady();
}

void MapBridge::notifyMapInitialized()
{
    emit mapInitialized();
}

void MapBridge::reportSkyPosition(
    double ra,
    double dec,
    double fovWidth,
    double fovHeight)
{
    // Validate sky coordinates

    if (!std::isfinite(ra) ||
        !std::isfinite(dec) ||
        ra < 0.0 ||
        ra > 360.0 ||
        dec < -90.0 ||
        dec > 90.0) {

        qWarning() << "MapBridge: invalid sky coordinates.";
        return;
    }

    // Validate field of view

    if (!std::isfinite(fovWidth) ||
        !std::isfinite(fovHeight) ||
        fovWidth <= 0.0 ||
        fovHeight <= 0.0) {

        qWarning() << "MapBridge: invalid FOV values.";
        return;
    }

    qInfo().noquote()
        << QStringLiteral(
               "Map selection: RA=%1 deg, Dec=%2 deg, "
               "FOV width=%3 deg, FOV height=%4 deg"
               )
               .arg(ra, 0, 'f', 8)
               .arg(dec, 0, 'f', 8)
               .arg(fovWidth, 0, 'f', 8)
               .arg(fovHeight, 0, 'f', 8);

    emit skyPositionSelected(
        ra,
        dec,
        fovWidth,
        fovHeight
        );
}

void MapBridge::reportCatalogObject(
    const QString &name,
    double ra,
    double dec)
{
    if (!std::isfinite(ra) ||
        !std::isfinite(dec) ||
        ra < 0.0 ||
        ra > 360.0 ||
        dec < -90.0 ||
        dec > 90.0) {

        return;
    }

    const QString objectName =
        name.trimmed().isEmpty()
            ? QStringLiteral("Catalog source")
            : name.trimmed();

    emit catalogObjectSelected(
        objectName,
        ra,
        dec
        );
}
