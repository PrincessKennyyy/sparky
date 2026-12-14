#include "objectresolver.h"

#include <QDebug>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>

#include <algorithm>
#include <cmath>

namespace
{

constexpr int REQUEST_TIMEOUT_MS = 10000;

// -------------------------------------------------
// Angular distance between two sky positions
// -------------------------------------------------

double angularDistanceDegrees(
    double ra1,
    double dec1,
    double ra2,
    double dec2
    )
{
    constexpr double DEG_TO_RAD =
        0.01745329251994329576923690768489;

    const double ra1Rad = ra1 * DEG_TO_RAD;
    const double ra2Rad = ra2 * DEG_TO_RAD;

    const double dec1Rad = dec1 * DEG_TO_RAD;
    const double dec2Rad = dec2 * DEG_TO_RAD;

    const double deltaRa = ra2Rad - ra1Rad;
    const double deltaDec = dec2Rad - dec1Rad;

    const double sinDec =
        std::sin(deltaDec / 2.0);

    const double sinRa =
        std::sin(deltaRa / 2.0);

    double haversine =
        sinDec * sinDec +
        std::cos(dec1Rad) *
            std::cos(dec2Rad) *
            sinRa * sinRa;

    haversine = std::clamp(
        haversine,
        0.0,
        1.0
        );

    const double distanceRadians =
        2.0 * std::asin(std::sqrt(haversine));

    return distanceRadians / DEG_TO_RAD;
}

// -------------------------------------------------
// CSV parser with UTF-8 and quoted-field support
// -------------------------------------------------

QList<QStringList> parseCsvRows(QByteArray data)
{
    QString text = QString::fromUtf8(data);

    // Remove UTF-8 BOM.

    if (text.startsWith(QChar(0xFEFF))) {
        text.remove(0, 1);
    }

    QList<QStringList> rows;

    QStringList row;
    QString cell;

    bool insideQuotes = false;

    for (qsizetype i = 0; i < text.size(); ++i) {

        const QChar ch = text.at(i);

        if (insideQuotes) {

            if (ch == QLatin1Char('"')) {

                // Escaped quotation mark.

                if (i + 1 < text.size() &&
                    text.at(i + 1) == QLatin1Char('"')) {

                    cell += QLatin1Char('"');
                    ++i;

                } else {

                    insideQuotes = false;
                }

            } else {

                cell += ch;
            }

        } else {

            if (ch == QLatin1Char('"')) {

                insideQuotes = true;

            } else if (ch == QLatin1Char(',')) {

                row.append(cell.trimmed());
                cell.clear();

            } else if (ch == QLatin1Char('\n')) {

                row.append(cell.trimmed());

                if (!(row.size() == 1 && row.first().isEmpty())) {
                    rows.append(row);
                }

                row.clear();
                cell.clear();

            } else if (ch != QLatin1Char('\r')) {

                cell += ch;
            }
        }
    }

    // Last row if the file has no trailing newline.

    if (!cell.isEmpty() || !row.isEmpty()) {

        row.append(cell.trimmed());

        if (!(row.size() == 1 && row.first().isEmpty())) {
            rows.append(row);
        }
    }

    return rows;
}

// -------------------------------------------------
// Find CSV column by name
// -------------------------------------------------

int findColumn(
    const QStringList &header,
    const QString &name
    )
{
    return header.indexOf(
        name,
        0,
        Qt::CaseInsensitive
        );
}

} // namespace


// =================================================
// ObjectResolver
// =================================================


// -------------------------------------------------
// Constructor
// -------------------------------------------------

ObjectResolver::ObjectResolver(QObject *parent)
    : QObject(parent)
{
    m_networkManager =
        new QNetworkAccessManager(this);

    qRegisterMetaType<SimbadObject>("SimbadObject");

    qRegisterMetaType<QList<SimbadObject>>(
        "QList<SimbadObject>"
        );

    // -------------------------------------------------
    // SIMBAD TAP servers
    // -------------------------------------------------

    // The order matches Aladin Lite 3.9.4 SIMBAD Pointer.
    //
    // 1. IDIA South Africa
    // 2. CfA Harvard
    // 3. CDS Strasbourg
    //
    // All mirrors are retained.

    m_mirrors = {

    QStringLiteral(
        "https://simbad.idia.ac.za/simbad/sim-tap/sync"
        ),

        QStringLiteral(
            "https://simbad.cfa.harvard.edu/simbad/sim-tap/sync"
            ),

        QStringLiteral(
            "https://simbad.cds.unistra.fr/simbad/sim-tap/sync"
            )
};
}


// -------------------------------------------------
// Start object lookup
// -------------------------------------------------

void ObjectResolver::resolve(
    double ra,
    double dec,
    double fovWidth,
    double fovHeight,
    int viewWidth,
    int viewHeight
    )
{
    // -------------------------------------------------
    // Validate sky coordinates
    // -------------------------------------------------

    if (!std::isfinite(ra) ||
        !std::isfinite(dec) ||
        ra < 0.0 ||
        ra > 360.0 ||
        dec < -90.0 ||
        dec > 90.0) {

        emit lookupFailed(
            QStringLiteral("Invalid sky coordinates.")
            );

        return;
    }

    // -------------------------------------------------
    // Validate field of view
    // -------------------------------------------------

    if (!std::isfinite(fovWidth) ||
        !std::isfinite(fovHeight) ||
        fovWidth <= 0.0 ||
        fovHeight <= 0.0) {

        emit lookupFailed(
            QStringLiteral("Invalid field of view.")
            );

        return;
    }

    // -------------------------------------------------
    // Validate view dimensions
    // -------------------------------------------------

    if (viewWidth <= 0 || viewHeight <= 0) {

        emit lookupFailed(
            QStringLiteral("Invalid Aladin view dimensions.")
            );

        return;
    }

    // -------------------------------------------------
    // Calculate the SIMBAD Pointer search radius
    // -------------------------------------------------

    // Aladin Lite 3.9.4:
    //
    // queryRadius = min(1, 15 * view.fov / view.largestDim)
    //
    // view.fov is the angular size along the larger
    // dimension of the view.
    //
    // largestDim is the larger pixel dimension.

    const double largestFov =
        std::max(fovWidth, fovHeight);

    const int largestDimension =
        std::max(viewWidth, viewHeight);

    m_searchRadiusDegrees =
        std::min(
            1.0,
            15.0 * largestFov /
                static_cast<double>(largestDimension)
            );

    if (!std::isfinite(m_searchRadiusDegrees) ||
        m_searchRadiusDegrees <= 0.0) {

        emit lookupFailed(
            QStringLiteral("Could not calculate search radius.")
            );

        return;
    }

    // -------------------------------------------------
    // Cancel previous request
    // -------------------------------------------------

    if (m_activeReply) {

        QNetworkReply *previousReply = m_activeReply;

        m_activeReply = nullptr;

        disconnect(
            previousReply,
            nullptr,
            this,
            nullptr
            );

        previousReply->abort();
        previousReply->deleteLater();
    }

    // -------------------------------------------------
    // Initialize new request
    // -------------------------------------------------

    ++m_requestId;

    m_requestedRa = ra;
    m_requestedDec = dec;

    m_lastError.clear();

    const double radiusArcmin =
        m_searchRadiusDegrees * 60.0;

    qInfo() << "SIMBAD lookup started:"
            << "RA =" << ra
            << "Dec =" << dec
            << "FOV width =" << fovWidth
            << "FOV height =" << fovHeight
            << "View size =" << viewWidth << "x" << viewHeight
            << "Search radius =" << m_searchRadiusDegrees
            << "deg"
            << "(" << radiusArcmin << "arcmin )";

    emit lookupStarted(
        ra,
        dec,
        m_searchRadiusDegrees
        );

    requestFromMirror(m_requestId, 0);
}


// -------------------------------------------------
// Send TAP request to the selected mirror
// -------------------------------------------------

void ObjectResolver::requestFromMirror(
    quint64 requestId,
    int mirrorIndex
    )
{
    if (requestId != m_requestId) {
        return;
    }

    // -------------------------------------------------
    // All mirrors have been checked
    // -------------------------------------------------

    if (mirrorIndex >= m_mirrors.size()) {

        QString message =
            QStringLiteral("All SIMBAD mirrors failed.");

        if (!m_lastError.isEmpty()) {

            message +=
                QStringLiteral(" Last error: ") + m_lastError;
        }

        emit lookupFailed(message);

        return;
    }

    const QString endpoint =
        m_mirrors.at(mirrorIndex);

    // -------------------------------------------------
    // ADQL query
    // -------------------------------------------------

    // This query reproduces the SIMBAD Pointer search:
    //
    // - TOP 1
    // - main_id
    // - ra
    // - dec
    // - nbref
    // - otype
    // - B magnitude
    // - order by nbref DESC
    //
    // The search radius is calculated from the current
    // Aladin viewport dimensions and FOV.

    const QString query = QStringLiteral(R"ADQL(
        SELECT TOP 1
            basic.main_id AS main_id,
            basic.ra AS ra,
            basic.dec AS dec,
            basic.nbref AS nbref,
            basic.otype AS otype,
            allfluxes.B AS B
        FROM basic
        LEFT OUTER JOIN allfluxes
            ON basic.oid = allfluxes.oidref
        WHERE CONTAINS(
            POINT('ICRS', basic.ra, basic.dec),
            CIRCLE(
                'ICRS',
                %1,
                %2,
                %3
            )
        ) = 1
        ORDER BY nbref DESC
    )ADQL")
                              .arg(QString::number(m_requestedRa, 'f', 8))
                              .arg(QString::number(m_requestedDec, 'f', 8))
                              .arg(QString::number(m_searchRadiusDegrees, 'f', 12));

    // -------------------------------------------------
    // TAP request parameters
    // -------------------------------------------------

    QUrlQuery form;

    form.addQueryItem(
        QStringLiteral("REQUEST"),
        QStringLiteral("doQuery")
        );

    form.addQueryItem(
        QStringLiteral("LANG"),
        QStringLiteral("ADQL")
        );

    form.addQueryItem(
        QStringLiteral("FORMAT"),
        QStringLiteral("csv")
        );

    form.addQueryItem(
        QStringLiteral("QUERY"),
        query
        );

    const QByteArray postData =
        form.toString(QUrl::FullyEncoded).toUtf8();

    // -------------------------------------------------
    // HTTP request
    // -------------------------------------------------

    QNetworkRequest request{QUrl(endpoint)};

    request.setHeader(
        QNetworkRequest::ContentTypeHeader,
        QStringLiteral("application/x-www-form-urlencoded")
        );

    request.setRawHeader(
        "Accept",
        "text/csv"
        );

    request.setRawHeader(
        "User-Agent",
        "Sparky astronomical desktop application"
        );

    request.setTransferTimeout(REQUEST_TIMEOUT_MS);

    qInfo() << "Sending SIMBAD request to:"
            << QUrl(endpoint).host();

    QNetworkReply *reply =
        m_networkManager->post(request, postData);

    m_activeReply = reply;

    connect(
        reply,
        &QNetworkReply::finished,
        this,
        [this, reply, requestId, mirrorIndex]() {

            handleReply(
                reply,
                requestId,
                mirrorIndex
                );
        }
        );
}


// -------------------------------------------------
// Handle TAP response
// -------------------------------------------------

void ObjectResolver::handleReply(
    QNetworkReply *reply,
    quint64 requestId,
    int mirrorIndex
    )
{
    // -------------------------------------------------
    // Ignore outdated responses
    // -------------------------------------------------

    if (requestId != m_requestId) {

        reply->deleteLater();
        return;
    }

    if (m_activeReply == reply) {
        m_activeReply = nullptr;
    }

    // -------------------------------------------------
    // Read HTTP response information
    // -------------------------------------------------

    const int httpStatus =
        reply->attribute(
                 QNetworkRequest::HttpStatusCodeAttribute
                 ).toInt();

    const QNetworkReply::NetworkError networkError =
        reply->error();

    const QString errorString =
        reply->errorString();

    QByteArray response;

    if (reply->isOpen() && reply->isReadable()) {
        response = reply->readAll();
    }

    const QString responseText =
        QString::fromUtf8(response).trimmed();

    const QString source =
        QUrl(m_mirrors.at(mirrorIndex)).host();

    reply->deleteLater();

    // -------------------------------------------------
    // HTTP errors
    // -------------------------------------------------

    if (networkError != QNetworkReply::NoError ||
        httpStatus < 200 ||
        httpStatus >= 300) {

        m_lastError =
            QString("%1: HTTP %2, %3")
                .arg(source)
                .arg(httpStatus)
                .arg(errorString);

        qWarning() << "SIMBAD request failed:"
                   << source
                   << "HTTP:" << httpStatus
                   << "Error:" << errorString;

        if (!responseText.isEmpty()) {

            qWarning().noquote()
            << "SIMBAD response body:"
            << responseText.left(3000);
        }

        requestFromMirror(
            requestId,
            mirrorIndex + 1
            );

        return;
    }

    // -------------------------------------------------
    // Parse CSV response
    // -------------------------------------------------

    const QList<QStringList> rows =
        parseCsvRows(response);

    if (rows.isEmpty()) {

        m_lastError =
            source + QStringLiteral(": empty CSV response");

        qWarning() << "SIMBAD returned an empty response.";

        qWarning().noquote()
            << "Response body:"
            << responseText.left(3000);

        requestFromMirror(
            requestId,
            mirrorIndex + 1
            );

        return;
    }

    const QStringList header = rows.first();

    // -------------------------------------------------
    // Find result columns
    // -------------------------------------------------

    const int nameColumn =
        findColumn(header, QStringLiteral("main_id"));

    const int raColumn =
        findColumn(header, QStringLiteral("ra"));

    const int decColumn =
        findColumn(header, QStringLiteral("dec"));

    const int referencesColumn =
        findColumn(header, QStringLiteral("nbref"));

    const int typeColumn =
        findColumn(header, QStringLiteral("otype"));

    const int bColumn =
        findColumn(header, QStringLiteral("B"));

    // -------------------------------------------------
    // Validate required columns
    // -------------------------------------------------

    // B is optional in the response parser.
    // The main object can still be displayed without it.

    if (nameColumn < 0 ||
        raColumn < 0 ||
        decColumn < 0 ||
        referencesColumn < 0 ||
        typeColumn < 0) {

        m_lastError =
            source + QStringLiteral(": unexpected CSV format");

        qWarning() << "Unexpected SIMBAD CSV format:"
                   << header;

        qWarning().noquote()
            << "Response body:"
            << responseText.left(3000);

        requestFromMirror(
            requestId,
            mirrorIndex + 1
            );

        return;
    }

    // -------------------------------------------------
    // A valid response with no rows means no match
    // -------------------------------------------------

    // This is a successful search result, not a server
    // failure. Do not repeat the same query on other mirrors.

    if (rows.size() < 2) {

        qInfo() << "SIMBAD returned no matching object from:"
                << source;

        emit objectNotFound(
            m_requestedRa,
            m_requestedDec,
            m_searchRadiusDegrees
            );

        return;
    }

    // -------------------------------------------------
    // Parse the primary object
    // -------------------------------------------------

    const QStringList &fields = rows.at(1);

    const int maxRequiredColumn =
        std::max(
            {
                nameColumn,
                raColumn,
                decColumn,
                referencesColumn,
                typeColumn
            }
            );

    if (fields.size() <= maxRequiredColumn) {

        m_lastError =
            source + QStringLiteral(": incomplete object record");

        qWarning() << "SIMBAD returned an incomplete object record.";

        requestFromMirror(
            requestId,
            mirrorIndex + 1
            );

        return;
    }

    SimbadObject object;

    object.mainId =
        fields.at(nameColumn).trimmed();

    // -------------------------------------------------
    // Coordinates
    // -------------------------------------------------

    bool raOk = false;
    bool decOk = false;

    object.ra =
        fields.at(raColumn).toDouble(&raOk);

    object.dec =
        fields.at(decColumn).toDouble(&decOk);

    // -------------------------------------------------
    // Bibliographic reference count
    // -------------------------------------------------

    bool referencesOk = false;

    object.referenceCount =
        fields.at(referencesColumn)
            .toULongLong(&referencesOk);

    if (!referencesOk) {
        object.referenceCount = 0;
    }

    // -------------------------------------------------
    // Object type
    // -------------------------------------------------

    object.objectType =
        fields.at(typeColumn).trimmed();

    // -------------------------------------------------
    // Validate object
    // -------------------------------------------------

    if (object.mainId.isEmpty() ||
        !raOk ||
        !decOk ||
        !std::isfinite(object.ra) ||
        !std::isfinite(object.dec) ||
        object.ra < 0.0 ||
        object.ra > 360.0 ||
        object.dec < -90.0 ||
        object.dec > 90.0) {

        m_lastError =
            source + QStringLiteral(": invalid object data");

        qWarning() << "SIMBAD returned invalid object coordinates.";

        requestFromMirror(
            requestId,
            mirrorIndex + 1
            );

        return;
    }

    // -------------------------------------------------
    // B magnitude
    // -------------------------------------------------

    if (bColumn >= 0 && bColumn < fields.size()) {

        bool bOk = false;

        const double b =
            fields.at(bColumn).toDouble(&bOk);

        if (bOk && std::isfinite(b)) {

            object.hasMagnitudeB = true;
            object.magnitudeB = b;
        }
    }

    // V magnitude is not requested by the fast query.
    // The corresponding structure fields remain unset.

    // -------------------------------------------------
    // Angular separation
    // -------------------------------------------------

    object.angularSeparationArcsec =
        angularDistanceDegrees(
            m_requestedRa,
            m_requestedDec,
            object.ra,
            object.dec
            ) * 3600.0;

    // -------------------------------------------------
    // Source server
    // -------------------------------------------------

    object.source = source;

    // -------------------------------------------------
    // Diagnostic output
    // -------------------------------------------------

    qInfo() << "SIMBAD primary object found:"
            << object.mainId;

    qInfo() << "Type:" << object.objectType
            << "References:" << object.referenceCount
            << "RA:" << object.ra
            << "Dec:" << object.dec
            << "B:" << (
                   object.hasMagnitudeB
                       ? QString::number(object.magnitudeB)
                       : QStringLiteral("N/A")
                   )
            << "Separation:"
            << object.angularSeparationArcsec
            << "arcsec";

    qInfo() << "SIMBAD server:"
            << source;

    // -------------------------------------------------
    // Send result to the application
    // -------------------------------------------------

    emit objectFound(
        object.mainId,
        object.ra,
        object.dec,
        object.objectType,
        object.source
        );

    QList<SimbadObject> objects;
    objects.append(object);

    emit objectsFound(objects);
}