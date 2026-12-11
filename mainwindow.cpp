#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QWebEngineView>
#include <QUrl>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    auto *webView = new QWebEngineView(this);

    const QString html = QStringLiteral(R"HTML(
<!DOCTYPE html>
<html lang="en">

<head>
    <meta charset="UTF-8">
    <meta name="viewport"
          content="width=device-width, initial-scale=1.0">

    <title>sparky - Aladin Lite</title>

    <style>
        html, body, #aladin-lite-div {
            width: 100%;
            height: 100%;
            margin: 0;
            padding: 0;
            overflow: hidden;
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

    <div id="status">Loading Aladin Lite...</div>

    <script type="module">

        const status = document.getElementById('status');

        async function initializeAladin() {

            try {

                status.textContent = 'Downloading Aladin Lite...';

                const aladinModule = await import(
                    'https://cdn.jsdelivr.net/npm/aladin-lite@3.9.4/dist/aladin.js'
                );

                // Поддерживаем оба варианта экспорта.
                const A = aladinModule.default ?? aladinModule.A;

                if (!A) {
                    throw new Error(
                        'Aladin API was not found. Available exports: ' +
                        Object.keys(aladinModule).join(', ')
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

                console.log('Aladin Lite initialized:', aladin);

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

    setCentralWidget(webView);
}

MainWindow::~MainWindow()
{
    delete ui;
}