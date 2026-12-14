#include "objectresolver.h"

#include <QDebug>
#include <QList>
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

// -------------------------------------------------
// Retrieve a CSV field safely
// -------------------------------------------------

QString csvField(
    const QStringList &fields,
    int column
    )
{
    if (column < 0 || column >= fields.size()) {
        return QString();
    }

    const QString value =
        fields.at(column).trimmed();

    if (value.isEmpty() ||
        value == QStringLiteral("--") ||
        value == QStringLiteral("null")) {

        return QString();
    }

    return value;
}

// -------------------------------------------------
// Parse an optional numeric field
// -------------------------------------------------

bool parseOptionalDouble(
    const QStringList &fields,
    int column,
    double &value
    )
{
    const QString text =
        csvField(fields, column);

    if (text.isEmpty()) {
        return false;
    }

    bool ok = false;

    const double parsed =
        text.toDouble(&ok);

    if (!ok || !std::isfinite(parsed)) {
        return false;
    }

    value = parsed;

    return true;
}

// -------------------------------------------------
// Escape an ADQL string literal
// -------------------------------------------------

QString escapeAdqlString(const QString &value)
{
    QString escaped = value;

    // SQL/ADQL string literals escape single quotes
    // by doubling them.

    escaped.replace(
        QStringLiteral("'"),
        QStringLiteral("''")
        );

    return escaped;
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

    qRegisterMetaType<SimbadObjectDetails>(
        "SimbadObjectDetails"
        );

    // -------------------------------------------------
    // SIMBAD TAP mirrors
    // -------------------------------------------------

    // The order follows Aladin Lite 3.9.4 Pointer.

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
// Start primary-object lookup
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
    // Validate FOV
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
    // Validate viewport dimensions
    // -------------------------------------------------

    if (viewWidth <= 0 || viewHeight <= 0) {

        emit lookupFailed(
            QStringLiteral("Invalid Aladin view dimensions.")
            );

        return;
    }

    // -------------------------------------------------
    // Calculate Pointer-compatible search radius
    // -------------------------------------------------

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
    // Cancel previous primary request
    // -------------------------------------------------

    if (m_activeReply) {

        QNetworkReply *previousReply =
            m_activeReply;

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
    // Cancel previous details request
    // -------------------------------------------------

    if (m_detailsReply) {

        QNetworkReply *previousReply =
            m_detailsReply;

        m_detailsReply = nullptr;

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
    m_lastDetailsError.clear();

    qInfo() << "SIMBAD lookup started:"
            << "RA =" << ra
            << "Dec =" << dec
            << "FOV width =" << fovWidth
            << "FOV height =" << fovHeight
            << "View size =" << viewWidth << "x" << viewHeight
            << "Search radius =" << m_searchRadiusDegrees
            << "deg";

    emit lookupStarted(
        ra,
        dec,
        m_searchRadiusDegrees
        );

    requestFromMirror(m_requestId, 0);
}


// -------------------------------------------------
// Primary-object request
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
    // All mirrors exhausted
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
    // Fast ADQL query
    // -------------------------------------------------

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
    // TAP request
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

    request.setRawHeader("Accept", "text/csv");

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
// Handle primary-object response
// -------------------------------------------------

void ObjectResolver::handleReply(
    QNetworkReply *reply,
    quint64 requestId,
    int mirrorIndex
    )
{
    if (requestId != m_requestId) {

        reply->deleteLater();
        return;
    }

    if (m_activeReply == reply) {
        m_activeReply = nullptr;
    }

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

        requestFromMirror(
            requestId,
            mirrorIndex + 1
            );

        return;
    }

    // -------------------------------------------------
    // Parse CSV
    // -------------------------------------------------

    const QList<QStringList> rows =
        parseCsvRows(response);

    if (rows.isEmpty()) {

        m_lastError =
            source + QStringLiteral(": empty CSV response");

        qWarning() << "SIMBAD returned an empty response.";

        requestFromMirror(
            requestId,
            mirrorIndex + 1
            );

        return;
    }

    const QStringList header = rows.first();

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

    if (nameColumn < 0 ||
        raColumn < 0 ||
        decColumn < 0 ||
        referencesColumn < 0 ||
        typeColumn < 0) {

        m_lastError =
            source + QStringLiteral(": unexpected CSV format");

        qWarning() << "Unexpected SIMBAD CSV format:"
                   << header;

        requestFromMirror(
            requestId,
            mirrorIndex + 1
            );

        return;
    }

    // -------------------------------------------------
    // No match
    // -------------------------------------------------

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

    const QStringList &fields =
        rows.at(1);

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

        requestFromMirror(
            requestId,
            mirrorIndex + 1
            );

        return;
    }

    SimbadObject object;

    object.mainId =
        fields.at(nameColumn).trimmed();

    bool raOk = false;
    bool decOk = false;

    object.ra =
        fields.at(raColumn).toDouble(&raOk);

    object.dec =
        fields.at(decColumn).toDouble(&decOk);

    bool referencesOk = false;

    object.referenceCount =
        fields.at(referencesColumn)
            .toULongLong(&referencesOk);

    if (!referencesOk) {
        object.referenceCount = 0;
    }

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

    object.angularSeparationArcsec =
        angularDistanceDegrees(
            m_requestedRa,
            m_requestedDec,
            object.ra,
            object.dec
            ) * 3600.0;

    object.source = source;

    // -------------------------------------------------
    // Display primary object immediately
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

    emit objectFound(
        object.mainId,
        object.ra,
        object.dec,
        object.objectType,
        object.source
        );

    emit objectsFound({object});

    // -------------------------------------------------
    // Start independent details request
    // -------------------------------------------------

    qInfo() << "SIMBAD details lookup started for:"
            << object.mainId;

    emit detailsLookupStarted(object.mainId);

    requestDetailsFromMirror(
        requestId,
        object.mainId,
        mirrorIndex,
        m_mirrors.size()
        );
}


// =================================================
// Extended object information
// =================================================


// -------------------------------------------------
// Start details request using the primary server
// -------------------------------------------------

void ObjectResolver::requestDetailsFromMirror(
    quint64 requestId,
    const QString &mainId,
    int mirrorIndex,
    int attemptsRemaining
    )
{
    if (requestId != m_requestId) {
        return;
    }

    if (attemptsRemaining <= 0) {

        emit objectDetailsFailed(
            mainId,
            m_lastDetailsError.isEmpty()
                ? QStringLiteral(
                      "Extended SIMBAD information is unavailable."
                      )
                : m_lastDetailsError
            );

        qWarning() << "SIMBAD details lookup failed:"
                   << m_lastDetailsError;

        return;
    }

    const QString endpoint =
        m_mirrors.at(mirrorIndex);

    // -------------------------------------------------
    // Escape the returned SIMBAD identifier
    // -------------------------------------------------

    const QString safeMainId =
        escapeAdqlString(mainId);

    // -------------------------------------------------
    // Extended ADQL query
    // -------------------------------------------------

    const QString query = QStringLiteral(R"ADQL(
        SELECT TOP 1
            basic.main_id AS main_id,
            basic.ra AS ra,
            basic.dec AS dec,
            basic.otype AS otype,
            basic.nbref AS nbref,

            basic.sp_type AS spectral_type,
            basic.morph_type AS morphological_type,

            basic.plx_value AS parallax_mas,
            basic.plx_err AS parallax_error_mas,

            basic.pmra AS pm_ra_mas_year,
            basic.pmdec AS pm_dec_mas_year,

            basic.rvz_type AS velocity_type,
            basic.rvz_radvel AS radial_velocity_km_s,
            basic.rvz_redshift AS redshift,

            basic.galdim_majaxis AS major_axis_arcmin,
            basic.galdim_minaxis AS minor_axis_arcmin,
            basic.galdim_angle AS position_angle_deg,

            basic.coo_bibcode AS coordinate_reference,
            basic.plx_bibcode AS parallax_reference,
            basic.pm_bibcode AS proper_motion_reference,
            basic.rvz_bibcode AS velocity_reference,
            basic.sp_bibcode AS spectral_type_reference,
            basic.morph_bibcode AS morphology_reference,
            basic.galdim_bibcode AS dimensions_reference,

            allfluxes.U AS mag_U,
            allfluxes.B AS mag_B,
            allfluxes.V AS mag_V,
            allfluxes.I AS mag_I,
            allfluxes.J AS mag_J,
            allfluxes.H AS mag_H,
            allfluxes.K AS mag_K

        FROM basic

        LEFT OUTER JOIN allfluxes
            ON basic.oid = allfluxes.oidref

        WHERE basic.main_id = '%1'
    )ADQL")
                              .arg(safeMainId);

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

    request.setRawHeader("Accept", "text/csv");

    request.setRawHeader(
        "User-Agent",
        "Sparky astronomical desktop application"
        );

    request.setTransferTimeout(REQUEST_TIMEOUT_MS);

    qInfo() << "Sending SIMBAD details request to:"
            << QUrl(endpoint).host();

    QNetworkReply *reply =
        m_networkManager->post(request, postData);

    m_detailsReply = reply;

    connect(
        reply,
        &QNetworkReply::finished,
        this,
        [this,
         reply,
         requestId,
         mainId,
         mirrorIndex,
         attemptsRemaining]() {

            handleDetailsReply(
                reply,
                requestId,
                mainId,
                mirrorIndex,
                attemptsRemaining
                );
        }
        );
}


// -------------------------------------------------
// Handle extended-information response
// -------------------------------------------------

void ObjectResolver::handleDetailsReply(
    QNetworkReply *reply,
    quint64 requestId,
    const QString &mainId,
    int mirrorIndex,
    int attemptsRemaining
    )
{
    if (requestId != m_requestId) {

        reply->deleteLater();
        return;
    }

    if (m_detailsReply == reply) {
        m_detailsReply = nullptr;
    }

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
    // HTTP/network errors
    // -------------------------------------------------

    if (networkError != QNetworkReply::NoError ||
        httpStatus < 200 ||
        httpStatus >= 300) {

        m_lastDetailsError =
            QString("%1: HTTP %2, %3")
                .arg(source)
                .arg(httpStatus)
                .arg(errorString);

        qWarning() << "SIMBAD details request failed:"
                   << source
                   << "HTTP:" << httpStatus
                   << "Error:" << errorString;

        const int nextMirror =
            (mirrorIndex + 1) % m_mirrors.size();

        requestDetailsFromMirror(
            requestId,
            mainId,
            nextMirror,
            attemptsRemaining - 1
            );

        return;
    }

    // -------------------------------------------------
    // Parse CSV
    // -------------------------------------------------

    const QList<QStringList> rows =
        parseCsvRows(response);

    if (rows.isEmpty()) {

        m_lastDetailsError =
            source + QStringLiteral(": empty CSV response");

        const int nextMirror =
            (mirrorIndex + 1) % m_mirrors.size();

        requestDetailsFromMirror(
            requestId,
            mainId,
            nextMirror,
            attemptsRemaining - 1
            );

        return;
    }

    const QStringList header =
        rows.first();

    // -------------------------------------------------
    // Find required columns
    // -------------------------------------------------

    const int nameColumn =
        findColumn(header, QStringLiteral("main_id"));

    const int raColumn =
        findColumn(header, QStringLiteral("ra"));

    const int decColumn =
        findColumn(header, QStringLiteral("dec"));

    const int typeColumn =
        findColumn(header, QStringLiteral("otype"));

    // All other fields are optional.

    if (nameColumn < 0 ||
        raColumn < 0 ||
        decColumn < 0 ||
        typeColumn < 0) {

        m_lastDetailsError =
            source + QStringLiteral(": unexpected details CSV format");

        qWarning() << "Unexpected SIMBAD details columns:"
                   << header;

        qWarning().noquote()
            << "SIMBAD details response:"
            << responseText.left(3000);

        const int nextMirror =
            (mirrorIndex + 1) % m_mirrors.size();

        requestDetailsFromMirror(
            requestId,
            mainId,
            nextMirror,
            attemptsRemaining - 1
            );

        return;
    }

    // -------------------------------------------------
    // No record on this mirror
    // -------------------------------------------------

    if (rows.size() < 2) {

        m_lastDetailsError =
            source + QStringLiteral(": object not present on this mirror");

        const int nextMirror =
            (mirrorIndex + 1) % m_mirrors.size();

        requestDetailsFromMirror(
            requestId,
            mainId,
            nextMirror,
            attemptsRemaining - 1
            );

        return;
    }

    const QStringList &fields =
        rows.at(1);

    if (fields.size() <=
        std::max(
            {
                nameColumn,
                raColumn,
                decColumn,
                typeColumn
            }
            )) {

        m_lastDetailsError =
            source + QStringLiteral(": incomplete details record");

        const int nextMirror =
            (mirrorIndex + 1) % m_mirrors.size();

        requestDetailsFromMirror(
            requestId,
            mainId,
            nextMirror,
            attemptsRemaining - 1
            );

        return;
    }

    // -------------------------------------------------
    // Build details object
    // -------------------------------------------------

    SimbadObjectDetails details;

    details.mainId =
        csvField(fields, nameColumn);

    bool raOk = false;
    bool decOk = false;

    details.ra =
        csvField(fields, raColumn).toDouble(&raOk);

    details.dec =
        csvField(fields, decColumn).toDouble(&decOk);

    details.objectType =
        csvField(fields, typeColumn);

    if (details.mainId.isEmpty() ||
        !raOk ||
        !decOk ||
        !std::isfinite(details.ra) ||
        !std::isfinite(details.dec) ||
        details.ra < 0.0 ||
        details.ra > 360.0 ||
        details.dec < -90.0 ||
        details.dec > 90.0) {

        m_lastDetailsError =
            source + QStringLiteral(": invalid details record");

        const int nextMirror =
            (mirrorIndex + 1) % m_mirrors.size();

        requestDetailsFromMirror(
            requestId,
            mainId,
            nextMirror,
            attemptsRemaining - 1
            );

        return;
    }

    // -------------------------------------------------
    // Find optional columns
    // -------------------------------------------------

    auto column = [&header](const QString &name) {
        return findColumn(header, name);
    };

    auto stringValue = [&fields, &column](const QString &name) {
        return csvField(fields, column(name));
    };

    auto numberValue =
        [&fields, &column](
            const QString &name,
            bool &hasValue
            ) {

            double value = 0.0;

            hasValue = parseOptionalDouble(
                fields,
                column(name),
                value
                );

            return value;
        };

    // -------------------------------------------------
    // Classification
    // -------------------------------------------------

    details.spectralType =
        stringValue(QStringLiteral("spectral_type"));

    details.morphologicalType =
        stringValue(QStringLiteral("morphological_type"));

    // -------------------------------------------------
    // Reference count
    // -------------------------------------------------

    bool referencesOk = false;

    details.referenceCount =
        stringValue(QStringLiteral("nbref"))
            .toULongLong(&referencesOk);

    if (!referencesOk) {
        details.referenceCount = 0;
    }

    // -------------------------------------------------
    // Parallax
    // -------------------------------------------------

    details.parallaxMas =
        numberValue(
            QStringLiteral("parallax_mas"),
            details.hasParallax
            );

    details.parallaxErrorMas =
        numberValue(
            QStringLiteral("parallax_error_mas"),
            details.hasParallaxError
            );

    // -------------------------------------------------
    // Proper motion
    // -------------------------------------------------

    details.properMotionRa =
        numberValue(
            QStringLiteral("pm_ra_mas_year"),
            details.hasProperMotionRa
            );

    details.properMotionDec =
        numberValue(
            QStringLiteral("pm_dec_mas_year"),
            details.hasProperMotionDec
            );

    // -------------------------------------------------
    // Radial velocity and redshift
    // -------------------------------------------------

    details.velocityType =
        stringValue(QStringLiteral("velocity_type"));

    details.radialVelocityKmS =
        numberValue(
            QStringLiteral("radial_velocity_km_s"),
            details.hasRadialVelocity
            );

    details.redshift =
        numberValue(
            QStringLiteral("redshift"),
            details.hasRedshift
            );

    // -------------------------------------------------
    // Angular dimensions
    // -------------------------------------------------

    details.majorAxisArcmin =
        numberValue(
            QStringLiteral("major_axis_arcmin"),
            details.hasMajorAxis
            );

    details.minorAxisArcmin =
        numberValue(
            QStringLiteral("minor_axis_arcmin"),
            details.hasMinorAxis
            );

    details.positionAngleDeg =
        numberValue(
            QStringLiteral("position_angle_deg"),
            details.hasPositionAngle
            );

    // -------------------------------------------------
    // Photometry
    // -------------------------------------------------

    const QStringList bands = {
        QStringLiteral("U"),
        QStringLiteral("B"),
        QStringLiteral("V"),
        QStringLiteral("I"),
        QStringLiteral("J"),
        QStringLiteral("H"),
        QStringLiteral("K")
    };

    for (const QString &band : bands) {

        const QString columnName =
            QStringLiteral("mag_") + band;

        bool hasMagnitude = false;

        const double magnitude =
            numberValue(columnName, hasMagnitude);

        if (hasMagnitude) {
            details.magnitudes.insert(
                band,
                magnitude
                );
        }
    }

    // -------------------------------------------------
    // Bibliographic provenance
    // -------------------------------------------------

    details.coordinateReference =
        stringValue(QStringLiteral("coordinate_reference"));

    details.parallaxReference =
        stringValue(QStringLiteral("parallax_reference"));

    details.properMotionReference =
        stringValue(QStringLiteral("proper_motion_reference"));

    details.velocityReference =
        stringValue(QStringLiteral("velocity_reference"));

    details.spectralTypeReference =
        stringValue(QStringLiteral("spectral_type_reference"));

    details.morphologyReference =
        stringValue(QStringLiteral("morphology_reference"));

    details.dimensionsReference =
        stringValue(QStringLiteral("dimensions_reference"));

    details.source = source;

    // -------------------------------------------------
    // Diagnostic output
    // -------------------------------------------------

    qInfo() << "SIMBAD extended information received:"
            << details.mainId;

    qInfo() << "Type:"
            << details.objectType;

    qInfo() << "Spectral type:"
            << (
                   details.spectralType.isEmpty()
                       ? QStringLiteral("N/A")
                       : details.spectralType
                   );

    qInfo() << "Morphological type:"
            << (
                   details.morphologicalType.isEmpty()
                       ? QStringLiteral("N/A")
                       : details.morphologicalType
                   );

    qInfo() << "Parallax available:"
            << details.hasParallax
            << details.parallaxMas
            << "mas";

    qInfo() << "Proper motion available:"
            << details.hasProperMotionRa
            << details.hasProperMotionDec;

    qInfo() << "Radial velocity available:"
            << details.hasRadialVelocity
            << details.radialVelocityKmS
            << "km/s";

    qInfo() << "Redshift available:"
            << details.hasRedshift
            << details.redshift;

    qInfo() << "Photometric bands:"
            << details.magnitudes.keys();

    qInfo() << "Bibliographic references:"
            << details.referenceCount;

    qInfo() << "Details source:"
            << details.source;

    // -------------------------------------------------
    // Send details to the application
    // -------------------------------------------------

    emit objectDetailsFound(details);
}