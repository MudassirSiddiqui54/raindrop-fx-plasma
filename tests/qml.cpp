#include <QDir>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QTemporaryDir>
#include <QPainter>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>
#include <QDebug>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const QString absolute = QDir(argv[1]).absolutePath() + "/contents/ui/";
    QQmlEngine engine;
    QQmlComponent view(&engine, QUrl::fromLocalFile(absolute + "RainView.qml"));
    std::unique_ptr<QObject> item(view.create());
    if (!item) {
        qCritical() << view.errors();
        return 1;
    }

    QQmlComponent desktop(&engine, QUrl::fromLocalFile(absolute + "main.qml"));
    if (!desktop.isReady()) {
        qCritical() << desktop.errors();
        return 2;
    }

    QQmlComponent preview(&engine, QUrl::fromLocalFile(absolute + "../tests/Preview.qml"));
    if (!preview.isReady()) {
        qCritical() << preview.errors();
        return 2;
    }

    QQmlComponent configFile(&engine, QUrl::fromLocalFile(absolute + "config.qml"));
    QObject configDialog;
    QObject wallpaperConfiguration;
    const QVariantMap plasmaProperties{
        {"configDialog", QVariant::fromValue(&configDialog)},
        {"wallpaperConfiguration", QVariant::fromValue(&wallpaperConfiguration)}
    };
    // Plasma creates the page once to discover its settings, then loads it with the saved values.
    std::unique_ptr<QObject> probe(configFile.createWithInitialProperties(plasmaProperties));
    if (!probe || configFile.isError() || !probe->property("cfg_Blur").isValid()
        || probe->property("configDialog").value<QObject *>() != &configDialog
        || probe->property("wallpaperConfiguration").value<QObject *>() != &wallpaperConfiguration) {
        qCritical() << configFile.errors();
        return 3;
    }
    auto savedProperties = plasmaProperties;
    savedProperties.insert("cfg_Blur", 5);
    savedProperties.insert("cfg_Lightning", true);
    std::unique_ptr<QObject> ui(configFile.createWithInitialProperties(savedProperties));
    if (!ui || configFile.isError() || ui->property("cfg_Blur").toInt() != 5
        || !ui->property("cfg_Lightning").toBool()
        || !ui->setProperty("cfg_Blur", 6) || ui->property("cfg_Blur").toInt() != 6) {
        qCritical() << configFile.errors();
        return 3;
    }

    QQuickWindow window;
    window.resize(640, 360);
    auto *viewItem = qobject_cast<QQuickItem *>(item.get());
    viewItem->setParentItem(window.contentItem());
    viewItem->setSize(QSizeF(640, 360));
    QTemporaryDir temp;
    QImage fixture(640, 360, QImage::Format_RGB32);
    fixture.fill(QColor("#dc4410"));
    {
        QPainter painter(&fixture);
        painter.fillRect(320, 0, 320, 360, QColor("#1550ba"));
    }
    const auto path = temp.filePath("test.png");
    if (!fixture.save(path))
        return 4;
    viewItem->setProperty("background", QUrl::fromLocalFile(path));
    window.show();
    QTimer::singleShot(700, &app, [&] {
        const auto image = window.grabWindow();
        if (image.isNull() || viewItem->property("rendering").toBool()
            || image.pixel(100, 100) == image.pixel(500, 250)) {
            qCritical() << "Static wallpaper fallback not displayed" << image.size() << viewItem->property("rendering");
            app.exit(4);
        } else {
            qInfo() << "Wallpaper entry QML, settings, and rendered software fallback passed.";
            app.quit();
        }
    });
    return app.exec();
}
