#ifndef OBJECTRESOLVER_H
#define OBJECTRESOLVER_H

#include <QObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <QMetaType>
#include <QMap>

class QNetworkAccessManager;
class QNetworkReply;

// -------------------------------------------------
// SIMBAD primary object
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
// Extended SIMBAD object information
// -------------------------------------------------

struct SimbadObjectDetails
{
    QString mainId;

    double ra = 0.0;
    double dec = 0.0;

    QString objectType;
    QString spectralType;
    QString morphologicalType;

    quint64 referenceCount = 0;

    // Parallax, mas

    bool hasParallax = false;
    double parallaxMas = 0.0;

    bool hasParallaxError = false;
    double parallaxErrorMas = 0.0;

    // Proper motion, mas/year

    bool hasProperMotionRa = false;
    double properMotionRa = 0.0;

    bool hasProperMotionDec = false;
    double properMotionDec = 0.0;

    // Radial velocity and redshift

    QString velocityType;

    bool hasRadialVelocity = false;
    double radialVelocityKmS = 0.0;

    bool hasRedshift = false;
    double redshift = 0.0;

    // Object dimensions, arcmin

    bool hasMajorAxis = false;
    double majorAxisArcmin = 0.0;

    bool hasMinorAxis = false;
    double minorAxisArcmin = 0.0;

    bool hasPositionAngle = false;
    double positionAngleDeg = 0.0;

    // Photometric magnitudes.
    // Key: U, B, V, I, J, H, K.

    QMap<QString, double> magnitudes;

    // Bibliographic provenance

    QString coordinateReference;
    QString parallaxReference;
    QString properMotionReference;
    QString velocityReference;
    QString spectralTypeReference;
    QString morphologyReference;
    QString dimensionsReference;

    // SIMBAD mirror used for this response

    QString source;
};

Q_DECLARE_METATYPE(SimbadObjectDetails)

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

    // Fast primary-object identification.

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

    void objectsFound(const QList<SimbadObject> &objects);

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

    // -------------------------------------------------
    // Extended object information
    // -------------------------------------------------

    void detailsLookupStarted(const QString &mainId);

    void objectDetailsFound(
        const SimbadObjectDetails &details
        );

    void objectDetailsFailed(
        const QString &mainId,
        const QString &message
        );

private:

    // Primary-object request.

    void requestFromMirror(
        quint64 requestId,
        int mirrorIndex
        );

    void handleReply(
        QNetworkReply *reply,
        quint64 requestId,
        int mirrorIndex
        );

    // Extended-information request.

    void requestDetailsFromMirror(
        quint64 requestId,
        const QString &mainId,
        int mirrorIndex,
        int attemptsRemaining
        );

    void handleDetailsReply(
        QNetworkReply *reply,
        quint64 requestId,
        const QString &mainId,
        int mirrorIndex,
        int attemptsRemaining
        );

    QNetworkAccessManager *m_networkManager = nullptr;

    QNetworkReply *m_activeReply = nullptr;
    QNetworkReply *m_detailsReply = nullptr;

    QStringList m_mirrors;

    double m_requestedRa = 0.0;
    double m_requestedDec = 0.0;

    double m_searchRadiusDegrees = 0.0;

    quint64 m_requestId = 0;

    QString m_lastError;
    QString m_lastDetailsError;
};

#endif // OBJECTRESOLVER_H