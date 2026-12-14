#include "mainwindow.h"
#include "map/skymapwidget.h"
#include "map/services/objectresolver.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSplitter>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QString>

// Создание текстовых элементов интерфейса
namespace
{
QLabel *createLabel(
    const QString &text,
    const QString &objectName = QString())
{
    auto *label = new QLabel(text);

    if (!objectName.isEmpty())
        label->setObjectName(objectName);

    return label;
}

// Карточка информационной панели
QFrame *createInfoCard(
    const QString &title,
    const QString &description)
{
    auto *card = new QFrame;
    card->setObjectName("infoCard");

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(6);

    auto *titleLabel = createLabel(title, "cardTitle");

    auto *descriptionLabel =
        createLabel(description, "mutedLabel");

    descriptionLabel->setWordWrap(true);

    layout->addWidget(titleLabel);
    layout->addWidget(descriptionLabel);

    return card;
}
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(
        "Sparky — Astronomical Research Workspace");

    resize(1440, 900);
    setMinimumSize(1100, 700);

    // -------------------------------------------------
    // Общий стиль приложения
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
    // Центральный виджет
    // -------------------------------------------------

    auto *centralWidget = new QWidget(this);

    auto *mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->setContentsMargins(14, 14, 14, 10);
    mainLayout->setSpacing(12);

    // -------------------------------------------------
    // Верхняя панель
    // -------------------------------------------------

    auto *topBar = new QFrame;
    topBar->setObjectName("topBar");

    auto *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(18, 12, 18, 12);
    topLayout->setSpacing(18);

    // Логотип и название

    auto *brandLayout = new QVBoxLayout;
    brandLayout->setSpacing(0);

    auto *brandLabel =
        createLabel("SPARKY", "brandLabel");

    auto *brandSubtitle =
        createLabel(
            "ASTRONOMICAL RESEARCH WORKSPACE",
            "brandSubtitle");

    brandLayout->addWidget(brandLabel);
    brandLayout->addWidget(brandSubtitle);

    topLayout->addLayout(brandLayout);

    // Поисковая строка

    auto *searchInput = new QLineEdit;
    searchInput->setObjectName("searchInput");

    searchInput->setPlaceholderText(
        "Search astronomical objects, images or archive IDs...");

    searchInput->setMinimumWidth(280);

    auto *searchButton =
        new QPushButton("Search");

    searchButton->setObjectName("searchButton");

    topLayout->addWidget(searchInput, 1);
    topLayout->addWidget(searchButton);

    mainLayout->addWidget(topBar);

    // -------------------------------------------------
    // Основная область: три панели
    // -------------------------------------------------

    auto *splitter = new QSplitter(Qt::Horizontal);

    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(6);

    // -------------------------------------------------
    // Левая панель Explorer
    // -------------------------------------------------

    auto *leftPanel = new QFrame;
    leftPanel->setObjectName("sidePanel");

    leftPanel->setMinimumWidth(210);
    leftPanel->setMaximumWidth(320);

    auto *leftLayout = new QVBoxLayout(leftPanel);

    leftLayout->setContentsMargins(16, 18, 16, 16);
    leftLayout->setSpacing(12);

    leftLayout->addWidget(
        createLabel("EXPLORER", "panelTitle"));

    leftLayout->addWidget(
        createLabel("WORKSPACE", "sectionTitle"));

    leftLayout->addWidget(
        createLabel("Projects", "mutedLabel"));

    leftLayout->addWidget(
        createLabel("Saved objects", "mutedLabel"));

    leftLayout->addSpacing(12);

    leftLayout->addWidget(
        createLabel("SEARCH RESULTS", "sectionTitle"));

    leftLayout->addWidget(
        createInfoCard(
            "No results yet",
            "Search results from supported astronomical archives "
            "will appear here."
            ));

    leftLayout->addStretch();

    leftLayout->addWidget(
        createLabel(
            "Astronomical data explorer",
            "mutedLabel"));

    // -------------------------------------------------
    // Центральная панель Sky Viewer
    // -------------------------------------------------

    auto *mapPanel = new QFrame;
    mapPanel->setObjectName("mapPanel");

    mapPanel->setMinimumWidth(420);

    auto *mapLayout = new QVBoxLayout(mapPanel);

    mapLayout->setContentsMargins(10, 10, 10, 10);
    mapLayout->setSpacing(8);

    // Заголовок карты

    auto *mapHeader = new QWidget;

    auto *mapHeaderLayout =
        new QHBoxLayout(mapHeader);

    mapHeaderLayout->setContentsMargins(4, 2, 4, 2);

    mapHeaderLayout->addWidget(
        createLabel("SKY VIEWER", "panelTitle"));

    mapHeaderLayout->addStretch();

    mapHeaderLayout->addWidget(
        createLabel("DSS Color · Equatorial", "mutedLabel"));

    mapLayout->addWidget(mapHeader);

    // -------------------------------------------------
    // Компонент астрономической карты
    // -------------------------------------------------

    auto *skyMap = new SkyMapWidget(mapPanel);

    mapLayout->addWidget(skyMap, 1);

    // -------------------------------------------------
    // Object Resolver
    // -------------------------------------------------

    auto *objectResolver = new ObjectResolver(this);

    // -------------------------------------------------
    // Правая панель Object Inspector
    // -------------------------------------------------

    auto *rightPanel = new QFrame;
    rightPanel->setObjectName("sidePanel");

    rightPanel->setMinimumWidth(270);
    rightPanel->setMaximumWidth(380);

    auto *rightLayout = new QVBoxLayout(rightPanel);

    rightLayout->setContentsMargins(16, 18, 16, 16);
    rightLayout->setSpacing(12);

    rightLayout->addWidget(
        createLabel("OBJECT INSPECTOR", "panelTitle"));

    rightLayout->addWidget(
        createLabel("SELECTED OBJECT", "sectionTitle"));

    // -------------------------------------------------
    // Выбранный объект
    // -------------------------------------------------

    auto *selectedObjectCard = new QFrame;
    selectedObjectCard->setObjectName("infoCard");

    auto *selectedObjectLayout =
        new QVBoxLayout(selectedObjectCard);

    selectedObjectLayout->setContentsMargins(12, 12, 12, 12);
    selectedObjectLayout->setSpacing(6);

    auto *selectedObjectNameLabel =
        createLabel("Nothing selected", "cardTitle");

    auto *selectedObjectCoordinatesLabel =
        createLabel(
            "Click the sky map to inspect a coordinate.",
            "mutedLabel"
            );

    selectedObjectCoordinatesLabel->setWordWrap(true);

    selectedObjectLayout->addWidget(selectedObjectNameLabel);
    selectedObjectLayout->addWidget(selectedObjectCoordinatesLabel);

    rightLayout->addWidget(selectedObjectCard);

    rightLayout->addSpacing(8);

    rightLayout->addWidget(
        createLabel("IMAGE PASSPORT", "sectionTitle"));

    rightLayout->addWidget(
        createInfoCard(
            "Image metadata",
            "Information about the source, telescope, "
            "instrument and observation will appear here."
            ));

    rightLayout->addSpacing(8);

    rightLayout->addWidget(
        createLabel("PROVENANCE", "sectionTitle"));

    rightLayout->addWidget(
        createInfoCard(
            "Data relationships",
            "Documented relationships between images, "
            "observations and scientific products."
            ));

    rightLayout->addStretch();

    // -------------------------------------------------
    // Добавление панелей в splitter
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

    // -------------------------------------------------
    // Строка состояния
    // -------------------------------------------------

    statusBar()->showMessage(
        "Ready · Sky Viewer is loading"
        );

    // -------------------------------------------------
    // Поиск — пока только подготовка интерфейса
    // -------------------------------------------------

    const auto submitSearch = [this, searchInput]() {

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
    // Связь карты с Object Inspector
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

    // Выбрана произвольная точка небесной сферы

    connect(
        skyMap,
        &SkyMapWidget::skyPositionSelected,
        this,
        [this, selectedObjectNameLabel,
         selectedObjectCoordinatesLabel](double ra, double dec) {

            selectedObjectNameLabel->setText("Sky position");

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

    // Выбран объект из каталога

    connect(
        skyMap,
        &SkyMapWidget::catalogObjectSelected,
        this,
        [this, selectedObjectNameLabel,
         selectedObjectCoordinatesLabel](
            const QString &name,
            double ra,
            double dec
            ) {

            selectedObjectNameLabel->setText(name);

            selectedObjectCoordinatesLabel->setText(
                QString("RA: %1°\nDec: %2°")
                    .arg(ra, 0, 'f', 6)
                    .arg(dec, 0, 'f', 6)
                );

            statusBar()->showMessage(
                "Catalog object selected: " + name,
                5000
                );
        }
        );


    // -------------------------------------------------
    // SIMBAD Object Resolver
    // -------------------------------------------------

    // Передаём координаты карты в сервис поиска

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

    // Поиск начался

    connect(
        objectResolver,
        &ObjectResolver::lookupStarted,
        this,
        [this,
         selectedObjectNameLabel,
         selectedObjectCoordinatesLabel]
        (
            double ra,
            double dec,
            double searchRadiusDegrees
            ) {

            const double radiusArcmin =
                searchRadiusDegrees * 60.0;

            const QString radiusText =
                QString("%1 arcmin")
                    .arg(radiusArcmin, 0, 'f', 2);

            selectedObjectNameLabel->setText(
                "Searching SIMBAD..."
                );

            selectedObjectCoordinatesLabel->setText(
                QString(
                    "RA: %1°\n"
                    "Dec: %2°\n"
                    "Search radius: %3"
                    )
                    .arg(ra, 0, 'f', 6)
                    .arg(dec, 0, 'f', 6)
                    .arg(radiusText)
                );

            statusBar()->showMessage(
                "Searching SIMBAD · Radius: " + radiusText
                );
        }
        );

    // Объект найден

    connect(
        objectResolver,
        &ObjectResolver::objectFound,
        this,
        [this,
         selectedObjectNameLabel,
         selectedObjectCoordinatesLabel]
        (
            const QString &name,
            double ra,
            double dec,
            const QString &objectType,
            const QString &source
            ) {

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
                6000
                );
        }
        );

    // Совпадений нет

    connect(
        objectResolver,
        &ObjectResolver::objectNotFound,
        this,
        [this,
         selectedObjectNameLabel,
         selectedObjectCoordinatesLabel]
        (
            double ra,
            double dec,
            double searchRadiusDegrees
            ) {

            const double radiusArcmin =
                searchRadiusDegrees * 60.0;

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
                    .arg(radiusArcmin, 0, 'f', 2)
                );

            statusBar()->showMessage(
                "No nearby SIMBAD object found.",
                5000
                );
        }
        );

    // Серверы недоступны или запрос завершился ошибкой

    connect(
        objectResolver,
        &ObjectResolver::lookupFailed,
        this,
        [this,
         selectedObjectNameLabel,
         selectedObjectCoordinatesLabel]
        (const QString &message) {

            selectedObjectNameLabel->setText(
                "SIMBAD unavailable"
                );

            selectedObjectCoordinatesLabel->setText(
                selectedObjectCoordinatesLabel->text()
                + "\n\n"
                + message
                );

            statusBar()->showMessage(
                "SIMBAD lookup failed: " + message,
                8000
                );
        }
        );
}

MainWindow::~MainWindow() = default;
