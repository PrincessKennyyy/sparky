#ifndef OBJECTRESOLVER_H
#define OBJECTRESOLVER_H

#include <QObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <QMetaType>

class QNetworkAccessManager;
class QNetworkReply;

// -------------------------------------------------
// SIMBAD object data
// -------------------------------------------------

struct SimbadObject
{
    QString mainId;

    double ra = 0.0;
    double dec = 0.0;

    QString objectType;

    quint64 referenceCount = 0;

    bool hasMagnitudeB = false;
    double magnitudeB = 0.0;

    bool hasMagnitudeV = false;
    double magnitudeV = 0.0;

    double angularSeparationArcsec = 0.0;

    QString source;
};

Q_DECLARE_METATYPE(SimbadObject)

// -------------------------------------------------
// ObjectResolver
// -------------------------------------------------

class ObjectResolver final : public QObject
{
    Q_OBJECT

public:
    explicit ObjectResolver(QObject *parent = nullptr);
    ~ObjectResolver() override = default;

public slots:

    // Запуск поиска с учётом масштаба карты.
    void resolve(
        double ra,
        double dec,
        double fovWidth,
        double fovHeight,
        int viewWidth,
        int viewHeight
        );

signals:

    void lookupStarted(
        double ra,
        double dec,
        double searchRadiusDegrees
        );

    // Список найденных объектов.
    // В текущем режиме быстрого поиска содержит
    // основной объект (максимум одну запись).
    void objectsFound(const QList<SimbadObject> &objects);

    // Основной найденный объект.
    void objectFound(
        const QString &name,
        double ra,
        double dec,
        const QString &objectType,
        const QString &source
        );

    void objectNotFound(
        double ra,
        double dec,
        double searchRadiusDegrees
        );

    void lookupFailed(const QString &message);

private:

    void requestFromMirror(
        quint64 requestId,
        int mirrorIndex
        );

    void handleReply(
        QNetworkReply *reply,
        quint64 requestId,
        int mirrorIndex
        );

    QNetworkAccessManager *m_networkManager = nullptr;
    QNetworkReply *m_activeReply = nullptr;

    QStringList m_mirrors;

    double m_requestedRa = 0.0;
    double m_requestedDec = 0.0;

    double m_searchRadiusDegrees = 0.0;

    quint64 m_requestId = 0;

    QString m_lastError;
};

#endif // OBJECTRESOLVER_H