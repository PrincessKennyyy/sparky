#include "mainwindow.h"
#include "map/skymapwidget.h"
#include "map/services/objectresolver.h"

#include <QFrame>
#include <QHash>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QPushButton>
#include <QScrollArea>
#include <QSizePolicy>
#include <QSplitter>
#include <QStatusBar>
#include <QString>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVariant>
#include <QWidget>

// -------------------------------------------------
// UI helper functions
// -------------------------------------------------

namespace
{

QLabel *createLabel(
    const QString &text,
    const QString &objectName = QString())
{
    auto *label = new QLabel(text);

    if (!objectName.isEmpty()) {
        label->setObjectName(objectName);
    }

    return label;
}


// -------------------------------------------------
// Simple information card
// -------------------------------------------------

QFrame *createInfoCard(
    const QString &title,
    const QString &description)
{
    auto *card = new QFrame;
    card->setObjectName("infoCard");

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(6);

    auto *titleLabel =
        createLabel(title, "cardTitle");

    auto *descriptionLabel =
        createLabel(description, "mutedLabel");

    descriptionLabel->setWordWrap(true);

    layout->addWidget(titleLabel);
    layout->addWidget(descriptionLabel);

    return card;
}


// -------------------------------------------------
// Detail card containing multiple property rows
// -------------------------------------------------

QFrame *createDetailCard(
    const QString &title,
    QVBoxLayout *&bodyLayout,
    QList<QFrame *> &trackedCards)
{
    auto *card = new QFrame;
    card->setObjectName("infoCard");
    card->setProperty("isDetailCard", true);
    card->setProperty("visibleDetailFieldCount", 0);

    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(12, 12, 12, 12);
    cardLayout->setSpacing(8);

    cardLayout->addWidget(
        createLabel(title, "cardTitle")
        );

    bodyLayout = new QVBoxLayout;
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(7);

    cardLayout->addLayout(bodyLayout);

    trackedCards.append(card);

    // Keep the card hidden until at least one detail row is visible.
    card->hide();

    return card;
}


// -------------------------------------------------
// Add a tracked property row
// -------------------------------------------------

QLabel *addDetailRow(
    QVBoxLayout *layout,
    const QString &title,
    QList<QLabel *> &trackedFields)
{
    auto *row = new QWidget;
    row->setObjectName("detailFieldRow");

    row->setProperty("detailFieldEvaluated", false);
    row->setProperty("detailFieldAvailable", false);
    row->setProperty("detailFieldShown", false);

    auto *rowLayout = new QHBoxLayout(row);
    rowLayout->setContentsMargins(0, 0, 0, 0);
    rowLayout->setSpacing(8);

    auto *titleLabel =
        createLabel(title, "mutedLabel");

    titleLabel->setMinimumWidth(105);
    titleLabel->setWordWrap(true);

    auto *valueLabel =
        createLabel("Not loaded", "detailValue");

    valueLabel->setWordWrap(true);
    valueLabel->setTextInteractionFlags(
        Qt::TextSelectableByMouse
        );

    rowLayout->addWidget(titleLabel);
    rowLayout->addWidget(valueLabel, 1);

    layout->addWidget(row);

    trackedFields.append(valueLabel);

    // A row is not displayed until its data has been evaluated.
    row->hide();

    return valueLabel;
}


// -------------------------------------------------
// Find the detail card containing a property row
// -------------------------------------------------

QFrame *findDetailCard(QWidget *row)
{
    for (QWidget *parent = row ? row->parentWidget() : nullptr;
         parent;
         parent = parent->parentWidget()) {

        auto *card = qobject_cast<QFrame *>(parent);

        if (card &&
            card->property("isDetailCard").toBool()) {
            return card;
        }
    }

    return nullptr;
}


// -------------------------------------------------
// Recalculate visibility after the missing-fields
// preference changes.
// -------------------------------------------------

void refreshDetailVisibility(
    const QList<QLabel *> &trackedFields,
    const QList<QFrame *> &trackedCards,
    bool showUnavailable)
{
    QHash<QFrame *, int> visibleCounts;

    for (QLabel *field : trackedFields) {

        if (!field) {
            continue;
        }

        QWidget *row = field->parentWidget();

        if (!row) {
            continue;
        }

        const bool evaluated =
            row->property("detailFieldEvaluated").toBool();

        const bool available =
            row->property("detailFieldAvailable").toBool();

        const bool shouldShow =
            evaluated && (available || showUnavailable);

        row->setProperty("detailFieldShown", shouldShow);
        row->setVisible(shouldShow);

        if (shouldShow) {
            if (QFrame *card = findDetailCard(row)) {
                ++visibleCounts[card];
            }
        }
    }

    for (QFrame *card : trackedCards) {

        if (!card) {
            continue;
        }

        const int visibleCount =
            visibleCounts.value(card, 0);

        card->setProperty(
            "visibleDetailFieldCount",
            visibleCount
            );

        card->setVisible(visibleCount > 0);
    }
}


// -------------------------------------------------
// Reset all information in one detail row
// -------------------------------------------------

void resetDetailField(QLabel *valueLabel)
{
    if (!valueLabel) {
        return;
    }

    QWidget *row = valueLabel->parentWidget();

    if (!row) {
        return;
    }

    valueLabel->setText("Not loaded");

    row->setProperty("detailFieldEvaluated", false);
    row->setProperty("detailFieldAvailable", false);
    row->setProperty("detailFieldShown", false);

    row->hide();
}


// -------------------------------------------------
// Set a field value and its availability state
// -------------------------------------------------

void setDetailField(
    QLabel *valueLabel,
    const QString &value,
    bool available,
    bool showUnavailable)
{
    if (!valueLabel) {
        return;
    }

    QWidget *row = valueLabel->parentWidget();

    if (!row) {
        return;
    }

    const bool wasShown =
        row->property("detailFieldShown").toBool();

    const bool shouldShow =
        available || showUnavailable;

    valueLabel->setText(
        available
            ? value
            : QStringLiteral("Not available in SIMBAD")
        );

    row->setProperty("detailFieldEvaluated", true);
    row->setProperty("detailFieldAvailable", available);
    row->setProperty("detailFieldShown", shouldShow);

    row->setVisible(shouldShow);

    // Keep a per-card visible-field count. This avoids
    // repeatedly traversing the widget tree for every field.
    if (wasShown != shouldShow) {

        if (QFrame *card = findDetailCard(row)) {

            int visibleCount =
                card->property("visibleDetailFieldCount").toInt();

            visibleCount += shouldShow ? 1 : -1;

            if (visibleCount < 0) {
                visibleCount = 0;
            }

            card->setProperty(
                "visibleDetailFieldCount",
                visibleCount
                );

            card->setVisible(visibleCount > 0);
        }
    }
}


// -------------------------------------------------
// Format optional numeric values
// -------------------------------------------------

QString formatOptional(
    bool available,
    double value,
    int precision,
    const QString &unit = QString())
{
    if (!available) {
        return QString();
    }

    QString result =
        QString::number(value, 'f', precision);

    if (!unit.isEmpty()) {
        result += QStringLiteral(" ") + unit;
    }

    return result;
}


// -------------------------------------------------
// Format SIMBAD velocity/redshift type
// -------------------------------------------------

QString formatVelocityType(const QString &type)
{
    const QString normalized =
        type.trimmed().toLower();

    if (normalized == QStringLiteral("v")) {
        return QStringLiteral("v — radial velocity");
    }

    if (normalized == QStringLiteral("z")) {
        return QStringLiteral("z — redshift");
    }

    if (normalized == QStringLiteral("c")) {
        return QStringLiteral("c — cz velocity");
    }

    return type;
}

} // namespace


// =================================================
// MainWindow
// =================================================

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(
        "Sparky — Astronomical Research Workspace"
        );

    resize(1440, 900);
    setMinimumSize(1100, 700);

    // -------------------------------------------------
    // Application stylesheet
    // -------------------------------------------------

    setStyleSheet(R"QSS(

        QMainWindow {
            background-color: #0b1120;
        }

        QWidget {
            color: #e5e7eb;
            font-family: "Segoe UI";
            font-size: 10pt;
        }

        QFrame#topBar,
        QFrame#sidePanel,
        QFrame#mapPanel {
            background-color: #111827;
            border: 1px solid #263244;
            border-radius: 12px;
        }

        QFrame#infoCard {
            background-color: #0f172a;
            border: 1px solid #2b3a4f;
            border-radius: 9px;
        }

        QLabel#brandLabel {
            color: #7dd3fc;
            font-size: 20pt;
            font-weight: bold;
        }

        QLabel#brandSubtitle {
            color: #94a3b8;
            font-size: 8pt;
        }

        QLabel#panelTitle {
            color: #e2e8f0;
            font-size: 12pt;
            font-weight: bold;
        }

        QLabel#sectionTitle {
            color: #7dd3fc;
            font-size: 9pt;
            font-weight: bold;
        }

        QLabel#cardTitle {
            color: #e2e8f0;
            font-weight: bold;
        }

        QLabel#mutedLabel {
            color: #94a3b8;
            font-size: 9pt;
        }

        QLabel#detailValue {
            color: #e5e7eb;
            font-size: 9pt;
        }

        QToolButton#scientificDetailsButton {
            background-color: #0f172a;
            color: #7dd3fc;
            border: 1px solid #2b3a4f;
            border-radius: 8px;
            padding: 11px 12px;
            font-weight: bold;
            text-align: left;
        }

        QToolButton#scientificDetailsButton:hover {
            background-color: #17243b;
            border-color: #3b82f6;
        }

        QPushButton#showUnavailableButton {
            background-color: #0f172a;
            color: #94a3b8;
            border: 1px solid #334155;
            border-radius: 7px;
            padding: 8px 10px;
            text-align: left;
        }

        QPushButton#showUnavailableButton:hover {
            border-color: #60a5fa;
            color: #e2e8f0;
        }

        QPushButton#showUnavailableButton:checked {
            background-color: #172d48;
            border-color: #3b82f6;
            color: #7dd3fc;
        }

        QLineEdit#searchInput {
            background-color: #0b1120;
            border: 1px solid #334155;
            border-radius: 8px;
            padding: 10px 12px;
            color: #f1f5f9;
        }

        QLineEdit#searchInput:focus {
            border: 1px solid #60a5fa;
        }

        QPushButton#searchButton {
            background-color: #2563eb;
            color: white;
            border: none;
            border-radius: 8px;
            padding: 10px 20px;
            font-weight: bold;
        }

        QPushButton#searchButton:hover {
            background-color: #3b82f6;
        }

        QSplitter::handle:horizontal {
            background-color: #0b1120;
            width: 6px;
        }

        QScrollArea#inspectorScrollArea {
            background: transparent;
            border: none;
        }

        QWidget#inspectorContent {
            background: transparent;
        }

        QStatusBar {
            background-color: #0b1120;
            color: #94a3b8;
            border-top: 1px solid #263244;
        }

        QStatusBar::item {
            border: none;
        }

    )QSS");

    // -------------------------------------------------
    // Central widget
    // -------------------------------------------------

    auto *centralWidget = new QWidget(this);

    auto *mainLayout =
        new QVBoxLayout(centralWidget);

    mainLayout->setContentsMargins(14, 14, 14, 10);
    mainLayout->setSpacing(12);

    // -------------------------------------------------
    // Top bar
    // -------------------------------------------------

    auto *topBar = new QFrame;
    topBar->setObjectName("topBar");

    auto *topLayout =
        new QHBoxLayout(topBar);

    topLayout->setContentsMargins(18, 12, 18, 12);
    topLayout->setSpacing(18);

    auto *brandLayout = new QVBoxLayout;

    brandLayout->setSpacing(0);

    brandLayout->addWidget(
        createLabel("SPARKY", "brandLabel")
        );

    brandLayout->addWidget(
        createLabel(
            "ASTRONOMICAL RESEARCH WORKSPACE",
            "brandSubtitle"
            )
        );

    topLayout->addLayout(brandLayout);

    auto *searchInput = new QLineEdit;

    searchInput->setObjectName("searchInput");

    searchInput->setPlaceholderText(
        "Search astronomical objects, images or archive IDs..."
        );

    searchInput->setMinimumWidth(280);

    auto *searchButton =
        new QPushButton("Search");

    searchButton->setObjectName("searchButton");

    topLayout->addWidget(searchInput, 1);
    topLayout->addWidget(searchButton);

    mainLayout->addWidget(topBar);

    // -------------------------------------------------
    // Main workspace splitter
    // -------------------------------------------------

    auto *splitter =
        new QSplitter(Qt::Horizontal);

    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(6);

    // -------------------------------------------------
    // Left panel: Explorer
    // -------------------------------------------------

    auto *leftPanel = new QFrame;

    leftPanel->setObjectName("sidePanel");
    leftPanel->setMinimumWidth(210);
    leftPanel->setMaximumWidth(320);

    auto *leftLayout =
        new QVBoxLayout(leftPanel);

    leftLayout->setContentsMargins(16, 18, 16, 16);
    leftLayout->setSpacing(12);

    leftLayout->addWidget(
        createLabel("EXPLORER", "panelTitle")
        );

    leftLayout->addWidget(
        createLabel("WORKSPACE", "sectionTitle")
        );

    leftLayout->addWidget(
        createLabel("Projects", "mutedLabel")
        );

    leftLayout->addWidget(
        createLabel("Saved objects", "mutedLabel")
        );

    leftLayout->addSpacing(12);

    leftLayout->addWidget(
        createLabel("SEARCH RESULTS", "sectionTitle")
        );

    leftLayout->addWidget(
        createInfoCard(
            "No results yet",
            "Search results from supported astronomical archives "
            "will appear here."
            )
        );

    leftLayout->addStretch();

    leftLayout->addWidget(
        createLabel(
            "Astronomical data explorer",
            "mutedLabel"
            )
        );

    // -------------------------------------------------
    // Center panel: Sky Viewer
    // -------------------------------------------------

    auto *mapPanel = new QFrame;

    mapPanel->setObjectName("mapPanel");
    mapPanel->setMinimumWidth(420);

    auto *mapLayout =
        new QVBoxLayout(mapPanel);

    mapLayout->setContentsMargins(10, 10, 10, 10);
    mapLayout->setSpacing(8);

    auto *mapHeader = new QWidget;

    auto *mapHeaderLayout =
        new QHBoxLayout(mapHeader);

    mapHeaderLayout->setContentsMargins(4, 2, 4, 2);

    mapHeaderLayout->addWidget(
        createLabel("SKY VIEWER", "panelTitle")
        );

    mapHeaderLayout->addStretch();

    mapHeaderLayout->addWidget(
        createLabel(
            "DSS Color · Equatorial",
            "mutedLabel"
            )
        );

    mapLayout->addWidget(mapHeader);

    auto *skyMap =
        new SkyMapWidget(mapPanel);

    mapLayout->addWidget(skyMap, 1);

    // -------------------------------------------------
    // Object Resolver
    // -------------------------------------------------

    auto *objectResolver =
        new ObjectResolver(this);

    // -------------------------------------------------
    // Right panel: Object Inspector
    // -------------------------------------------------

    auto *rightPanel = new QFrame;

    rightPanel->setObjectName("sidePanel");
    rightPanel->setMinimumWidth(270);
    rightPanel->setMaximumWidth(380);

    auto *rightLayout =
        new QVBoxLayout(rightPanel);

    rightLayout->setContentsMargins(16, 18, 16, 16);
    rightLayout->setSpacing(12);

    rightLayout->addWidget(
        createLabel("OBJECT INSPECTOR", "panelTitle")
        );

    // -------------------------------------------------
    // Inspector scroll area
    // -------------------------------------------------

    auto *inspectorScroll =
        new QScrollArea;

    inspectorScroll->setObjectName(
        "inspectorScrollArea"
        );

    inspectorScroll->setWidgetResizable(true);

    inspectorScroll->setFrameShape(
        QFrame::NoFrame
        );

    inspectorScroll->setHorizontalScrollBarPolicy(
        Qt::ScrollBarAlwaysOff
        );

    auto *inspectorContent =
        new QWidget;

    inspectorContent->setObjectName(
        "inspectorContent"
        );

    auto *inspectorLayout =
        new QVBoxLayout(inspectorContent);

    inspectorLayout->setContentsMargins(0, 0, 0, 0);
    inspectorLayout->setSpacing(10);

    // -------------------------------------------------
    // Selected object card
    // -------------------------------------------------

    auto *selectedObjectCard =
        new QFrame;

    selectedObjectCard->setObjectName("infoCard");

    auto *selectedObjectLayout =
        new QVBoxLayout(selectedObjectCard);

    selectedObjectLayout->setContentsMargins(
        12, 12, 12, 12
        );

    selectedObjectLayout->setSpacing(7);

    selectedObjectLayout->addWidget(
        createLabel("SELECTED OBJECT", "sectionTitle")
        );

    auto *selectedObjectNameLabel =
        createLabel(
            "Nothing selected",
            "cardTitle"
            );

    selectedObjectNameLabel->setWordWrap(true);

    auto *selectedObjectCoordinatesLabel =
        createLabel(
            "Click the sky map to inspect an object.",
            "mutedLabel"
            );

    selectedObjectCoordinatesLabel->setWordWrap(true);
    selectedObjectCoordinatesLabel->setTextInteractionFlags(
        Qt::TextSelectableByMouse
        );

    auto *detailsStatusLabel =
        createLabel(
            "Waiting for object selection.",
            "mutedLabel"
            );

    detailsStatusLabel->setWordWrap(true);

    selectedObjectLayout->addWidget(
        selectedObjectNameLabel
        );

    selectedObjectLayout->addWidget(
        selectedObjectCoordinatesLabel
        );

    selectedObjectLayout->addWidget(
        detailsStatusLabel
        );

    inspectorLayout->addWidget(selectedObjectCard);

    // =================================================
    // Scientific details controls
    // =================================================

    QList<QLabel *> detailValueLabels;
    QList<QFrame *> detailCards;

    // -------------------------------------------------
    // Expand/collapse button
    // -------------------------------------------------

    auto *scientificDetailsButton =
        new QToolButton;

    scientificDetailsButton->setObjectName(
        "scientificDetailsButton"
        );

    scientificDetailsButton->setText(
        "SCIENTIFIC DETAILS"
        );

    scientificDetailsButton->setToolButtonStyle(
        Qt::ToolButtonTextBesideIcon
        );

    scientificDetailsButton->setArrowType(
        Qt::RightArrow
        );

    scientificDetailsButton->setCheckable(true);
    scientificDetailsButton->setChecked(false);
    scientificDetailsButton->setEnabled(false);

    scientificDetailsButton->setSizePolicy(
        QSizePolicy::Expanding,
        QSizePolicy::Fixed
        );

    inspectorLayout->addWidget(
        scientificDetailsButton
        );

    // -------------------------------------------------
    // Show unavailable fields button
    // -------------------------------------------------

    auto *showUnavailableButton =
        new QPushButton("Show fields without data");

    showUnavailableButton->setObjectName(
        "showUnavailableButton"
        );

    showUnavailableButton->setCheckable(true);
    showUnavailableButton->setChecked(false);
    showUnavailableButton->setEnabled(false);

    showUnavailableButton->setToolTip(
        "Display parameters that SIMBAD does not provide."
        );

    inspectorLayout->addWidget(
        showUnavailableButton
        );

    // -------------------------------------------------
    // Collapsible scientific details container
    // -------------------------------------------------

    auto *scientificDetailsContent =
        new QWidget;

    scientificDetailsContent->setObjectName(
        "scientificDetailsContent"
        );

    auto *scientificDetailsLayout =
        new QVBoxLayout(scientificDetailsContent);

    scientificDetailsLayout->setContentsMargins(
        0, 0, 0, 0
        );

    scientificDetailsLayout->setSpacing(10);

    // Closed by default.
    scientificDetailsContent->setVisible(false);


    // =================================================
    // Scientific classification
    // =================================================

    QVBoxLayout *classificationLayout = nullptr;

    scientificDetailsLayout->addWidget(
        createDetailCard(
            "SCIENTIFIC CLASSIFICATION",
            classificationLayout,
            detailCards
            )
        );

    auto *objectTypeValue =
        addDetailRow(
            classificationLayout,
            "Primary classification",
            detailValueLabels
            );

    auto *spectralTypeValue =
        addDetailRow(
            classificationLayout,
            "Spectral type",
            detailValueLabels
            );

    auto *morphologicalTypeValue =
        addDetailRow(
            classificationLayout,
            "Morphology",
            detailValueLabels
            );


    // =================================================
    // Astrometry and proper motion
    // =================================================

    QVBoxLayout *astrometryLayout = nullptr;

    scientificDetailsLayout->addWidget(
        createDetailCard(
            "ASTROMETRY & MOTION",
            astrometryLayout,
            detailCards
            )
        );

    auto *raValue =
        addDetailRow(
            astrometryLayout,
            "RA",
            detailValueLabels
            );

    auto *decValue =
        addDetailRow(
            astrometryLayout,
            "Dec",
            detailValueLabels
            );

    auto *parallaxValue =
        addDetailRow(
            astrometryLayout,
            "Parallax",
            detailValueLabels
            );

    auto *parallaxErrorValue =
        addDetailRow(
            astrometryLayout,
            "Parallax error",
            detailValueLabels
            );

    auto *properMotionRaValue =
        addDetailRow(
            astrometryLayout,
            "PM RA",
            detailValueLabels
            );

    auto *properMotionDecValue =
        addDetailRow(
            astrometryLayout,
            "PM Dec",
            detailValueLabels
            );


    // =================================================
    // Velocity and redshift
    // =================================================

    QVBoxLayout *velocityLayout = nullptr;

    scientificDetailsLayout->addWidget(
        createDetailCard(
            "VELOCITY & REDSHIFT",
            velocityLayout,
            detailCards
            )
        );

    auto *velocityTypeValue =
        addDetailRow(
            velocityLayout,
            "Measurement type",
            detailValueLabels
            );

    auto *radialVelocityValue =
        addDetailRow(
            velocityLayout,
            "Radial velocity",
            detailValueLabels
            );

    auto *redshiftValue =
        addDetailRow(
            velocityLayout,
            "Redshift",
            detailValueLabels
            );


    // =================================================
    // Angular dimensions
    // =================================================

    QVBoxLayout *dimensionsLayout = nullptr;

    scientificDetailsLayout->addWidget(
        createDetailCard(
            "ANGULAR DIMENSIONS",
            dimensionsLayout,
            detailCards
            )
        );

    auto *majorAxisValue =
        addDetailRow(
            dimensionsLayout,
            "Major axis",
            detailValueLabels
            );

    auto *minorAxisValue =
        addDetailRow(
            dimensionsLayout,
            "Minor axis",
            detailValueLabels
            );

    auto *positionAngleValue =
        addDetailRow(
            dimensionsLayout,
            "Position angle",
            detailValueLabels
            );


    // =================================================
    // Photometry
    // =================================================

    QVBoxLayout *photometryLayout = nullptr;

    scientificDetailsLayout->addWidget(
        createDetailCard(
            "PHOTOMETRY",
            photometryLayout,
            detailCards
            )
        );

    // Keep filters as separate fields instead of one long string.

    auto *magnitudeUValue =
        addDetailRow(
            photometryLayout,
            "U",
            detailValueLabels
            );

    auto *magnitudeBValue =
        addDetailRow(
            photometryLayout,
            "B",
            detailValueLabels
            );

    auto *magnitudeVValue =
        addDetailRow(
            photometryLayout,
            "V",
            detailValueLabels
            );

    auto *magnitudeIValue =
        addDetailRow(
            photometryLayout,
            "I",
            detailValueLabels
            );

    auto *magnitudeJValue =
        addDetailRow(
            photometryLayout,
            "J",
            detailValueLabels
            );

    auto *magnitudeHValue =
        addDetailRow(
            photometryLayout,
            "H",
            detailValueLabels
            );

    auto *magnitudeKValue =
        addDetailRow(
            photometryLayout,
            "K",
            detailValueLabels
            );


    // =================================================
    // Data provenance
    // =================================================

    QVBoxLayout *provenanceLayout = nullptr;

    scientificDetailsLayout->addWidget(
        createDetailCard(
            "DATA PROVENANCE",
            provenanceLayout,
            detailCards
            )
        );

    auto *referenceCountValue =
        addDetailRow(
            provenanceLayout,
            "References",
            detailValueLabels
            );

    auto *sourceValue =
        addDetailRow(
            provenanceLayout,
            "SIMBAD mirror",
            detailValueLabels
            );

    auto *coordinateReferenceValue =
        addDetailRow(
            provenanceLayout,
            "Coordinates",
            detailValueLabels
            );

    auto *parallaxReferenceValue =
        addDetailRow(
            provenanceLayout,
            "Parallax",
            detailValueLabels
            );

    auto *properMotionReferenceValue =
        addDetailRow(
            provenanceLayout,
            "Proper motion",
            detailValueLabels
            );

    auto *velocityReferenceValue =
        addDetailRow(
            provenanceLayout,
            "Velocity",
            detailValueLabels
            );

    auto *spectralReferenceValue =
        addDetailRow(
            provenanceLayout,
            "Spectral type",
            detailValueLabels
            );

    auto *morphologyReferenceValue =
        addDetailRow(
            provenanceLayout,
            "Morphology",
            detailValueLabels
            );

    auto *dimensionsReferenceValue =
        addDetailRow(
            provenanceLayout,
            "Dimensions",
            detailValueLabels
            );


    // =================================================
    // Image passport
    // =================================================

    scientificDetailsLayout->addWidget(
        createInfoCard(
            "IMAGE PASSPORT",
            "Image-specific metadata, including the archive, "
            "instrument, observation date and processing level, "
            "will be connected in a later stage."
            )
        );

    scientificDetailsLayout->addStretch();

    inspectorLayout->addWidget(
        scientificDetailsContent
        );

    inspectorLayout->addStretch();

    // -------------------------------------------------
    // Reset extended information
    // -------------------------------------------------

    const auto resetDetails = [
                                  detailValueLabels,
                                  detailCards,
                                  scientificDetailsButton,
                                  scientificDetailsContent,
                                  showUnavailableButton
    ]() {

        for (QLabel *field : detailValueLabels) {
            resetDetailField(field);
        }

        for (QFrame *card : detailCards) {
            card->setProperty("visibleDetailFieldCount", 0);
            card->hide();
        }

        // A new selection starts with a clean, collapsed inspector.
        scientificDetailsButton->setChecked(false);
        scientificDetailsContent->setVisible(false);
        scientificDetailsButton->setEnabled(false);

        showUnavailableButton->setChecked(false);
        showUnavailableButton->setEnabled(false);
    };

    inspectorScroll->setWidget(inspectorContent);

    rightLayout->addWidget(
        inspectorScroll,
        1
        );

    // -------------------------------------------------
    // Add three panels to splitter
    // -------------------------------------------------

    splitter->addWidget(leftPanel);
    splitter->addWidget(mapPanel);
    splitter->addWidget(rightPanel);

    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setStretchFactor(2, 0);

    splitter->setSizes({250, 850, 330});

    mainLayout->addWidget(splitter, 1);

    setCentralWidget(centralWidget);

    // =================================================
    // Scientific details expand/collapse
    // =================================================

    connect(
        scientificDetailsButton,
        &QToolButton::toggled,
        this,
        [scientificDetailsButton,
         scientificDetailsContent](bool expanded) {

            scientificDetailsContent->setVisible(expanded);

            scientificDetailsButton->setArrowType(
                expanded
                    ? Qt::DownArrow
                    : Qt::RightArrow
                );
        }
        );

    // =================================================
    // Show/hide fields without data
    // =================================================

    connect(
        showUnavailableButton,
        &QPushButton::toggled,
        this,
        [showUnavailableButton,
         scientificDetailsButton,
         detailValueLabels,
         detailCards](bool showUnavailable) {

            if (showUnavailable) {
                scientificDetailsButton->setChecked(true);
            }

            showUnavailableButton->setText(
                showUnavailable
                    ? "Hide fields without data"
                    : "Show fields without data"
                );

            refreshDetailVisibility(
                detailValueLabels,
                detailCards,
                showUnavailable
                );
        }
        );

    // -------------------------------------------------
    // Status bar
    // -------------------------------------------------

    statusBar()->showMessage(
        "Ready · Sky Viewer is loading"
        );

    // -------------------------------------------------
    // Search interface placeholder
    // -------------------------------------------------

    const auto submitSearch = [
                                  this,
                                  searchInput
    ]() {

        if (searchInput->text().trimmed().isEmpty()) {

            statusBar()->showMessage(
                "Enter an object name or archive identifier.",
                5000
                );

            return;
        }

        statusBar()->showMessage(
            "Archive search will be connected in a later stage.",
            6000
            );
    };

    connect(
        searchButton,
        &QPushButton::clicked,
        this,
        submitSearch
        );

    connect(
        searchInput,
        &QLineEdit::returnPressed,
        this,
        submitSearch
        );

    // -------------------------------------------------
    // WebChannel status
    // -------------------------------------------------

    connect(
        skyMap,
        &SkyMapWidget::webChannelReady,
        this,
        [this]() {

            statusBar()->showMessage(
                "Qt WebChannel connected",
                5000
                );
        }
        );

    // -------------------------------------------------
    // Aladin initialization status
    // -------------------------------------------------

    connect(
        skyMap,
        &SkyMapWidget::mapInitialized,
        this,
        [this]() {

            statusBar()->showMessage(
                "Aladin Lite initialized · WebChannel connected",
                5000
                );
        }
        );

    // -------------------------------------------------
    // Arbitrary sky position selection
    // -------------------------------------------------

    connect(
        skyMap,
        &SkyMapWidget::skyPositionSelected,
        this,
        [this,
         selectedObjectNameLabel,
         selectedObjectCoordinatesLabel]
        (
            double ra,
            double dec
            ) {

            selectedObjectNameLabel->setText(
                "Sky position"
                );

            selectedObjectCoordinatesLabel->setText(
                QString("RA: %1°\nDec: %2°")
                    .arg(ra, 0, 'f', 6)
                    .arg(dec, 0, 'f', 6)
                );

            statusBar()->showMessage(
                "Sky coordinates received from Aladin Lite",
                4000
                );
        }
        );

    // -------------------------------------------------
    // Catalog object selection
    // -------------------------------------------------

    connect(
        skyMap,
        &SkyMapWidget::catalogObjectSelected,
        this,
        [this,
         resetDetails,
         selectedObjectNameLabel,
         selectedObjectCoordinatesLabel,
         detailsStatusLabel]
        (
            const QString &name,
            double ra,
            double dec
            ) {

            // Catalog clicks do not yet trigger a SIMBAD
            // details lookup. Clear the previous object's
            // data to avoid displaying stale information.

            resetDetails();

            selectedObjectNameLabel->setText(name);

            selectedObjectCoordinatesLabel->setText(
                QString("RA: %1°\nDec: %2°")
                    .arg(ra, 0, 'f', 6)
                    .arg(dec, 0, 'f', 6)
                );

            detailsStatusLabel->setText(
                "Catalog source selected. "
                "Extended SIMBAD lookup for catalog clicks "
                "is not connected yet."
                );

            statusBar()->showMessage(
                "Catalog object selected: " + name,
                5000
                );
        }
        );

    // =================================================
    // SIMBAD lookup
    // =================================================

    // -------------------------------------------------
    // Forward viewport selection to ObjectResolver
    // -------------------------------------------------

    connect(
        skyMap,
        &SkyMapWidget::skyPositionWithFovSelected,
        objectResolver,
        [objectResolver](
            double ra,
            double dec,
            double fovWidth,
            double fovHeight,
            int viewWidth,
            int viewHeight
            ) {

            objectResolver->resolve(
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
    // Primary lookup started
    // -------------------------------------------------

    connect(
        objectResolver,
        &ObjectResolver::lookupStarted,
        this,
        [
            this,
            resetDetails,
            selectedObjectNameLabel,
            selectedObjectCoordinatesLabel,
            detailsStatusLabel
    ](
            double ra,
            double dec,
            double searchRadiusDegrees
            ) {

            resetDetails();

            selectedObjectNameLabel->setText(
                "Searching SIMBAD..."
                );

            selectedObjectCoordinatesLabel->setText(
                QString(
                    "RA: %1°\n"
                    "Dec: %2°\n"
                    "Search radius: %3 arcmin"
                    )
                    .arg(ra, 0, 'f', 6)
                    .arg(dec, 0, 'f', 6)
                    .arg(
                        searchRadiusDegrees * 60.0,
                        0,
                        'f',
                        2
                        )
                );

            detailsStatusLabel->setText(
                "Waiting for primary object identification."
                );

            statusBar()->showMessage(
                "Searching SIMBAD..."
                );
        }
        );

    // -------------------------------------------------
    // Primary object found
    // -------------------------------------------------

    connect(
        objectResolver,
        &ObjectResolver::objectFound,
        this,
        [
            this,
            selectedObjectNameLabel,
            selectedObjectCoordinatesLabel
    ](
            const QString &name,
            double ra,
            double dec,
            const QString &objectType,
            const QString &source
            ) {

            // Ignore a response belonging to a selection that
            // has since been replaced by another catalog click.
            if (selectedObjectNameLabel->text() != "Searching SIMBAD...") {
                return;
            }

            selectedObjectNameLabel->setText(name);

            selectedObjectCoordinatesLabel->setText(
                QString(
                    "SIMBAD type: %1\n"
                    "RA: %2°\n"
                    "Dec: %3°\n"
                    "Source: %4"
                    )
                    .arg(
                        objectType.isEmpty()
                            ? QStringLiteral("Unknown")
                            : objectType
                        )
                    .arg(ra, 0, 'f', 6)
                    .arg(dec, 0, 'f', 6)
                    .arg(source)
                );

            statusBar()->showMessage(
                "SIMBAD object found: " + name,
                5000
                );
        }
        );

    // -------------------------------------------------
    // No primary object found
    // -------------------------------------------------

    connect(
        objectResolver,
        &ObjectResolver::objectNotFound,
        this,
        [
            this,
            resetDetails,
            selectedObjectNameLabel,
            selectedObjectCoordinatesLabel,
            detailsStatusLabel
    ](
            double ra,
            double dec,
            double searchRadiusDegrees
            ) {

            if (selectedObjectNameLabel->text() != "Searching SIMBAD...") {
                return;
            }

            resetDetails();

            selectedObjectNameLabel->setText(
                "No catalog match"
                );

            selectedObjectCoordinatesLabel->setText(
                QString(
                    "RA: %1°\n"
                    "Dec: %2°\n"
                    "No SIMBAD object found within %3 arcmin."
                    )
                    .arg(ra, 0, 'f', 6)
                    .arg(dec, 0, 'f', 6)
                    .arg(
                        searchRadiusDegrees * 60.0,
                        0,
                        'f',
                        2
                        )
                );

            detailsStatusLabel->setText(
                "No detailed information available."
                );

            statusBar()->showMessage(
                "No nearby SIMBAD object found.",
                5000
                );
        }
        );

    // -------------------------------------------------
    // Primary lookup failed
    // -------------------------------------------------

    connect(
        objectResolver,
        &ObjectResolver::lookupFailed,
        this,
        [
            this,
            selectedObjectNameLabel,
            selectedObjectCoordinatesLabel,
            detailsStatusLabel
    ](
            const QString &message
            ) {

            if (selectedObjectNameLabel->text() != "Searching SIMBAD...") {
                return;
            }

            selectedObjectNameLabel->setText(
                "SIMBAD unavailable"
                );

            selectedObjectCoordinatesLabel->setText(
                message
                );

            detailsStatusLabel->setText(
                "Primary object identification failed."
                );

            statusBar()->showMessage(
                "SIMBAD lookup failed: " + message,
                8000
                );
        }
        );

    // =================================================
    // Extended SIMBAD information
    // =================================================

    // -------------------------------------------------
    // Details lookup started
    // -------------------------------------------------

    connect(
        objectResolver,
        &ObjectResolver::detailsLookupStarted,
        this,
        [
            this,
            selectedObjectNameLabel,
            detailsStatusLabel
    ](
            const QString &mainId
            ) {

            if (selectedObjectNameLabel->text().simplified() !=
                mainId.simplified()) {
                return;
            }

            detailsStatusLabel->setText(
                "Loading extended information for "
                + mainId
                + "..."
                );

            statusBar()->showMessage(
                "Loading detailed SIMBAD information..."
                );
        }
        );

    // -------------------------------------------------
    // Extended information received
    // -------------------------------------------------

    connect(
        objectResolver,
        &ObjectResolver::objectDetailsFound,
        this,
        [
            this,
            showUnavailableButton,
            scientificDetailsButton,

            selectedObjectNameLabel,
            detailsStatusLabel,

            objectTypeValue,
            spectralTypeValue,
            morphologicalTypeValue,

            raValue,
            decValue,
            parallaxValue,
            parallaxErrorValue,
            properMotionRaValue,
            properMotionDecValue,

            velocityTypeValue,
            radialVelocityValue,
            redshiftValue,

            majorAxisValue,
            minorAxisValue,
            positionAngleValue,

            magnitudeUValue,
            magnitudeBValue,
            magnitudeVValue,
            magnitudeIValue,
            magnitudeJValue,
            magnitudeHValue,
            magnitudeKValue,

            referenceCountValue,
            sourceValue,

            coordinateReferenceValue,
            parallaxReferenceValue,
            properMotionReferenceValue,
            velocityReferenceValue,
            spectralReferenceValue,
            morphologyReferenceValue,
            dimensionsReferenceValue
    ](
            const SimbadObjectDetails &details
            ) {

            // A slower details response must not overwrite
            // the Inspector after the user selected another object.
            if (selectedObjectNameLabel->text().simplified() !=
                details.mainId.simplified()) {
                return;
            }

            scientificDetailsButton->setEnabled(true);
            showUnavailableButton->setEnabled(true);

            const bool showUnavailable =
                showUnavailableButton->isChecked();

            // -------------------------------------------------
            // Helper for optional text fields
            // -------------------------------------------------

            const auto setTextField = [
                                          showUnavailable
            ](
                                          QLabel *label,
                                          const QString &value
                                          ) {

                const bool available =
                    !value.trimmed().isEmpty();

                setDetailField(
                    label,
                    value,
                    available,
                    showUnavailable
                    );
            };

            // -------------------------------------------------
            // Helper for photometric fields
            // -------------------------------------------------

            const auto setMagnitude = [
                                          &details,
                                          showUnavailable
            ](
                                          QLabel *label,
                                          const QString &band
                                          ) {

                const auto it =
                    details.magnitudes.constFind(band);

                const bool available =
                    it != details.magnitudes.cend();

                const QString value =
                    available
                        ? QString("%1 mag").arg(
                              it.value(),
                              0,
                              'f',
                              3
                              )
                        : QString();

                setDetailField(
                    label,
                    value,
                    available,
                    showUnavailable
                    );
            };


            // =================================================
            // Selected object
            // =================================================

            selectedObjectNameLabel->setText(
                details.mainId
                );


            // =================================================
            // Scientific classification
            // =================================================

            setTextField(
                objectTypeValue,
                details.objectType
                );

            setTextField(
                spectralTypeValue,
                details.spectralType
                );

            setTextField(
                morphologicalTypeValue,
                details.morphologicalType
                );


            // =================================================
            // Astrometry
            // =================================================

            setDetailField(
                raValue,
                formatOptional(
                    true,
                    details.ra,
                    8,
                    QStringLiteral("deg")
                    ),
                true,
                showUnavailable
                );

            setDetailField(
                decValue,
                formatOptional(
                    true,
                    details.dec,
                    8,
                    QStringLiteral("deg")
                    ),
                true,
                showUnavailable
                );

            setDetailField(
                parallaxValue,
                formatOptional(
                    details.hasParallax,
                    details.parallaxMas,
                    4,
                    QStringLiteral("mas")
                    ),
                details.hasParallax,
                showUnavailable
                );

            setDetailField(
                parallaxErrorValue,
                formatOptional(
                    details.hasParallaxError,
                    details.parallaxErrorMas,
                    4,
                    QStringLiteral("mas")
                    ),
                details.hasParallaxError,
                showUnavailable
                );

            setDetailField(
                properMotionRaValue,
                formatOptional(
                    details.hasProperMotionRa,
                    details.properMotionRa,
                    4,
                    QStringLiteral("mas/yr")
                    ),
                details.hasProperMotionRa,
                showUnavailable
                );

            setDetailField(
                properMotionDecValue,
                formatOptional(
                    details.hasProperMotionDec,
                    details.properMotionDec,
                    4,
                    QStringLiteral("mas/yr")
                    ),
                details.hasProperMotionDec,
                showUnavailable
                );


            // =================================================
            // Velocity and redshift
            // =================================================

            setTextField(
                velocityTypeValue,
                formatVelocityType(details.velocityType)
                );

            setDetailField(
                radialVelocityValue,
                formatOptional(
                    details.hasRadialVelocity,
                    details.radialVelocityKmS,
                    3,
                    QStringLiteral("km/s")
                    ),
                details.hasRadialVelocity,
                showUnavailable
                );

            setDetailField(
                redshiftValue,
                formatOptional(
                    details.hasRedshift,
                    details.redshift,
                    8
                    ),
                details.hasRedshift,
                showUnavailable
                );


            // =================================================
            // Angular dimensions
            // =================================================

            setDetailField(
                majorAxisValue,
                formatOptional(
                    details.hasMajorAxis,
                    details.majorAxisArcmin,
                    3,
                    QStringLiteral("arcmin")
                    ),
                details.hasMajorAxis,
                showUnavailable
                );

            setDetailField(
                minorAxisValue,
                formatOptional(
                    details.hasMinorAxis,
                    details.minorAxisArcmin,
                    3,
                    QStringLiteral("arcmin")
                    ),
                details.hasMinorAxis,
                showUnavailable
                );

            setDetailField(
                positionAngleValue,
                formatOptional(
                    details.hasPositionAngle,
                    details.positionAngleDeg,
                    2,
                    QStringLiteral("deg")
                    ),
                details.hasPositionAngle,
                showUnavailable
                );


            // =================================================
            // Photometry
            // =================================================

            setMagnitude(magnitudeUValue, QStringLiteral("U"));
            setMagnitude(magnitudeBValue, QStringLiteral("B"));
            setMagnitude(magnitudeVValue, QStringLiteral("V"));
            setMagnitude(magnitudeIValue, QStringLiteral("I"));
            setMagnitude(magnitudeJValue, QStringLiteral("J"));
            setMagnitude(magnitudeHValue, QStringLiteral("H"));
            setMagnitude(magnitudeKValue, QStringLiteral("K"));


            // =================================================
            // Data provenance
            // =================================================

            setDetailField(
                referenceCountValue,
                QString::number(details.referenceCount),
                true,
                showUnavailable
                );

            setTextField(
                sourceValue,
                details.source
                );

            setTextField(
                coordinateReferenceValue,
                details.coordinateReference
                );

            setTextField(
                parallaxReferenceValue,
                details.parallaxReference
                );

            setTextField(
                properMotionReferenceValue,
                details.properMotionReference
                );

            setTextField(
                velocityReferenceValue,
                details.velocityReference
                );

            setTextField(
                spectralReferenceValue,
                details.spectralTypeReference
                );

            setTextField(
                morphologyReferenceValue,
                details.morphologyReference
                );

            setTextField(
                dimensionsReferenceValue,
                details.dimensionsReference
                );


            // =================================================
            // Status
            // =================================================

            detailsStatusLabel->setText(
                "Extended information loaded from SIMBAD."
                );

            statusBar()->showMessage(
                "SIMBAD details loaded: " + details.mainId,
                6000
                );
        }
        );

    // -------------------------------------------------
    // Extended information failed
    // -------------------------------------------------

    connect(
        objectResolver,
        &ObjectResolver::objectDetailsFailed,
        this,
        [
            this,
            selectedObjectNameLabel,
            detailsStatusLabel
    ](
            const QString &mainId,
            const QString &message
            ) {

            if (selectedObjectNameLabel->text().simplified() !=
                mainId.simplified()) {
                return;
            }

            detailsStatusLabel->setText(
                "Additional information for "
                + mainId
                + " could not be loaded: "
                + message
                );

            statusBar()->showMessage(
                "SIMBAD details unavailable: " + message,
                8000
                );
        }
        );
}


// -------------------------------------------------
// Destructor
// -------------------------------------------------

MainWindow::~MainWindow() = default;