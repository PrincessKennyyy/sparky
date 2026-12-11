
#include "mainwindow.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSplitter>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QWebEngineView>
#include <QUrl>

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
    // Aladin Lite
    // -------------------------------------------------

    auto *webView = new QWebEngineView(mapPanel);

    webView->setMinimumSize(400, 400);

    const QString html = QStringLiteral(R"HTML(
<!DOCTYPE html>
<html lang="en">

<head>
    <meta charset="UTF-8">

    <meta name="viewport"
          content="width=device-width, initial-scale=1.0">

    <title>Sparky - Aladin Lite</title>

    <style>
        html, body, #aladin-lite-div {
            width: 100%;
            height: 100%;
            margin: 0;
            padding: 0;
            overflow: hidden;
            background: #050914;
        }

        #status {
            position: fixed;
            top: 10px;
            left: 10px;
            z-index: 1000;

            padding: 8px 12px;

            background: rgba(15, 23, 42, 0.85);
            color: white;

            font-family: Arial, sans-serif;
            border-radius: 6px;

            pointer-events: none;
        }
    </style>
</head>

<body>

    <div id="aladin-lite-div"></div>

    <div id="status">
        Loading Aladin Lite...
    </div>

    <script type="module">

        const status = document.getElementById('status');

        async function initializeAladin() {

            try {

                status.textContent = 'Downloading Aladin Lite...';

                const aladinModule = await import(
                    'https://cdn.jsdelivr.net/npm/aladin-lite@3.9.4/dist/aladin.js'
                );

                const A = aladinModule.default ?? aladinModule.A;

                if (!A) {
                    throw new Error(
                        'Aladin API was not found.'
                    );
                }

                status.textContent = 'Initializing Aladin Lite...';

                await A.init;

                const aladin = A.aladin(
                    '#aladin-lite-div',
                    {
                        survey: 'https://skies.esac.esa.int/DSSColor',
                        target: '10.6847 +41.2692',
                        fov: 4,
                        cooFrame: 'equatorial',
                        showCooGrid: true,
                        showCooGridControl: true,
                        showSimbadPointerControl: true
                    }
                );

                status.textContent = 'Aladin Lite initialized';

                console.log(
                    'Aladin Lite initialized:',
                    aladin
                );

            } catch (error) {

                status.textContent =
                    'Aladin Lite error: ' + error.message;

                console.error(
                    'Aladin Lite initialization failed:',
                    error
                );

            }
        }

        initializeAladin();

    </script>

</body>
</html>
)HTML");

    webView->setHtml(
        html,
        QUrl("https://cdn.jsdelivr.net/npm/aladin-lite@3.9.4/")
        );

    mapLayout->addWidget(webView, 1);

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

    rightLayout->addWidget(
        createInfoCard(
            "Nothing selected",
            "Select an object on the sky viewer or search "
            "for a target to inspect its scientific data."
            ));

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
}

MainWindow::~MainWindow() = default;
