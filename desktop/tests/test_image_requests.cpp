#include "data/EvwRepository.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QHostAddress>
#include <QList>
#include <QSet>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <cstdio>
#include <utility>

namespace {
bool waitFor(const auto& predicate) {
    QElapsedTimer timer;
    timer.start();
    while (!predicate() && timer.elapsed() < 5000) {
        QCoreApplication::processEvents();
        QThread::msleep(1);
    }
    return predicate();
}
}

int main(int argc, char** argv) {
    QTemporaryDir cache;
    if (!cache.isValid()) return 1;
    qputenv("XDG_CACHE_HOME", cache.path().toUtf8());
    qputenv("no_proxy", "127.0.0.1");
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("evwlite-image-tests"));
    QImage image(12, 8, QImage::Format_RGB32);
    image.fill(Qt::blue);
    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG")) return 1;

    QTcpServer server;
    if (!server.listen(QHostAddress::LocalHost)) return 1;

    QList<QTcpSocket*> waiting;
    QSet<QString> ready;
    bool identityRequested = true;
    int rejectedRequests = 0;
    int encodedRequests = 0;

    const auto sendImage = [png](QTcpSocket* socket) {
        // Deliver a normal image in two separately scheduled body chunks.
        socket->write("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\n");
        const auto sendChunk = [socket](const QByteArray& part) {
            socket->write(QByteArray::number(part.size(), 16) + "\r\n" + part + "\r\n");
        };
        sendChunk(png.first(png.size() / 2));
        QTimer::singleShot(10, socket, [socket, png, sendChunk]() {
            sendChunk(png.sliced(png.size() / 2));
            socket->write("0\r\n\r\n");
            socket->disconnectFromHost();
        });
    };
    QObject::connect(&server, &QTcpServer::newConnection, &server, [&]() {
        auto* socket = server.nextPendingConnection();
        QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        QObject::connect(socket, &QTcpSocket::readyRead, socket, [&, socket, request = QByteArray()]() mutable {
            request += socket->readAll();
            if (!request.contains("\r\n\r\n")) return;
            identityRequested &= request.toLower().contains("\r\naccept-encoding: identity\r\n");
            const QByteArray path = request.split(' ').value(1);
            if (path.startsWith("/queued/")) {
                waiting.append(socket);
            } else if (path == "/redirect") {
                socket->write("HTTP/1.1 302 Found\r\nLocation: /image\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                socket->disconnectFromHost();
            } else if (path == "/declared-size" && ++rejectedRequests == 1) {
                // The client should close this reply based on the header alone.
                socket->write("HTTP/1.1 200 OK\r\nContent-Length: 8388609\r\n\r\n");
            } else if (path == "/encoded" && ++encodedRequests == 1) {
                socket->write("HTTP/1.1 200 OK\r\nContent-Encoding: gzip\r\nConnection: close\r\n\r\n" + png);
                socket->disconnectFromHost();
            } else {
                sendImage(socket);
            }
        });
    });

    evw::EvwRepository repo;
    QObject::connect(&repo, &evw::EvwRepository::imageReady, &repo,
                     [&](const QString& url, const QPixmap& pixmap) {
        if (pixmap.size() == QSize(12, 8)) ready.insert(url);
    });
    const QString base = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
    for (int i = 0; i < 5; ++i) repo.requestImage(base + QStringLiteral("/queued/%1").arg(i));
    if (!waitFor([&] { return waiting.size() == 4; })) {
        std::fputs("Expected four active image requests\n", stderr);
        return 1;
    }
    for (auto* socket : std::exchange(waiting, {})) sendImage(socket);
    if (!waitFor([&] { return waiting.size() == 1; })) return 1;
    sendImage(waiting.takeFirst());

    const QString redirect = base + QStringLiteral("/redirect");
    const QString oversized = base + QStringLiteral("/declared-size");
    const QString encoded = base + QStringLiteral("/encoded");
    repo.requestImage(redirect);
    repo.requestImage(oversized);
    repo.requestImage(encoded);
    if (!waitFor([&] {
        // Retry is ignored while the original URL is in flight.
        if (rejectedRequests == 1) repo.requestImage(oversized);
        if (encodedRequests == 1) repo.requestImage(encoded);
        return ready.size() == 8;
    })) {
        std::fputs("Expected small chunked images, a redirect, and successful retries after rejection\n", stderr);
        return 1;
    }
    return identityRequested && rejectedRequests == 2 && encodedRequests == 2 ? 0 : 1;
}
