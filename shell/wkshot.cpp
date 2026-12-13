// wkshot - first light of QtWebKit on QNX 6.5: load a URL into a QWebPage (offscreen QPA), paint the main frame
// into a QImage and save it as a PNG. Usage: wkshot URL OUT.png [WIDTH HEIGHT [TIMEOUT_S]]
#include <QApplication>
#include <QImage>
#include <QPainter>
#include <QTimer>
#include <QElapsedTimer>
#include <QNetworkReply>
#include <QNetworkAccessManager>
#include <QSslError>
#include <QWebPage>
#include <QWebFrame>
#include <QWebSettings>
#include <cstdio>

class Page : public QWebPage {
protected:
    void javaScriptConsoleMessage(const QString &msg, int line, const QString &src) override
    { std::printf("js: %s (%s:%d)\n", qPrintable(msg), qPrintable(src), line); }
};

static void shot(QWebPage &page, const QString &out)
{
    QImage img(page.viewportSize(), QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    page.mainFrame()->render(&p);
    p.end();
    std::printf("save %s: %d\n", qPrintable(out), img.save(out, "PNG") ? 1 : 0);
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    if (argc < 3) { std::fprintf(stderr, "usage: wkshot URL OUT.png [W H [TIMEOUT_S [SETTLE_MS]]]\n"); return 2; }
    const QUrl url(QString::fromLocal8Bit(argv[1]));
    const QString out = QString::fromLocal8Bit(argv[2]);
    const int w = argc > 4 ? atoi(argv[3]) : 1280, h = argc > 4 ? atoi(argv[4]) : 480;
    const int timeout = argc > 5 ? atoi(argv[5]) : 60;

    QWebSettings::globalSettings()->setAttribute(QWebSettings::JavascriptEnabled, true);
    // sites keep settings in localStorage; WebKit keeps it off until a storage path is given
    const QString store = qEnvironmentVariableIsSet("WK_STORE") ? qEnvironmentVariable("WK_STORE") : QStringLiteral("/dev/shmem/wkstore");
    QWebSettings::globalSettings()->setAttribute(QWebSettings::LocalStorageEnabled, true);
    QWebSettings::globalSettings()->setLocalStoragePath(store);
    QWebSettings::globalSettings()->setOfflineStoragePath(store);
    Page page;
    page.setViewportSize(QSize(w, h));
    // first light only: no CA bundle and a Jan 01 clock in the guest yet, so certificate errors are reported, not fatal
    QObject::connect(page.networkAccessManager(), &QNetworkAccessManager::sslErrors,
                     [](QNetworkReply *r, const QList<QSslError> &errs) {
                         for (const QSslError &e : errs) std::printf("ssl: %s\n", qPrintable(e.errorString()));
                         r->ignoreSslErrors();
                     });
    QObject::connect(page.networkAccessManager(), &QNetworkAccessManager::finished, [](QNetworkReply *r) {
        std::printf("net %d %s\n", r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), qPrintable(r->url().toString()));
    });
    QElapsedTimer t; t.start();
    QObject::connect(&page, &QWebPage::loadFinished, [&](bool ok) {
        std::printf("loadFinished ok=%d after %lld ms, title=%s\n", ok, (long long)t.elapsed(),
                    qPrintable(page.mainFrame()->title()));
        QTimer::singleShot(argc > 6 ? atoi(argv[6]) : 1500, [&] { shot(page, out); app.quit(); });   // let late layout/fonts settle
    });
    QTimer::singleShot(timeout * 1000, [&] { std::printf("timeout\n"); shot(page, out); app.exit(1); });
    page.mainFrame()->load(url);
    return app.exec();
}
