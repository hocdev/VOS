// Run with the packaged Qt compatibility library and the API route list.
// The test transport never connects to a server, including for POST tests.
#include <QCoreApplication>
#include <QFile>
#include <QHttpMultiPart>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTextStream>
#include <cstdlib>

class Capture final : public QNetworkAccessManager {
public:
    QNetworkRequest last;
    QByteArray body;
    Operation op = UnknownOperation;
    QNetworkReply *createRequest(Operation method, const QNetworkRequest &request,
                                 QIODevice *data) override
    {
        last = request;
        op = method;
        body = data ? data->readAll() : QByteArray();
        return QNetworkAccessManager::createRequest(GetOperation, QNetworkRequest(QUrl("data:,ok")));
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    Capture transport;
    if (argc != 2) return 2;
    QFile file(argv[1]);
    if (!file.open(QIODevice::ReadOnly)) return 2;
    QTextStream input(&file);
    const QString base = "https://linux.hocdev.com/";
    int active = 0, disabled = 0;
    while (!input.atEnd()) {
        const auto route = input.readLine().trimmed();
        if (route.isEmpty()) continue;
        const bool removed = route.endsWith("/getUserInfo") || route.endsWith("/getInstallData")
                             || route.contains("/software/comment/");
        for (const auto &suffix : {"", "/", "/index.php"}) {
            QUrl url(base + route + suffix + "?keyword=a%26b%2Bc&pageNo=2");
            QNetworkRequest req(url);
            req.setRawHeader("arch", "x86_64");
            transport.get(req);
            if (removed) {
                if (transport.last.url().scheme() != "data") qFatal("Unexpected account request");
                transport.post(req, QByteArray("test"));
                if (transport.last.url().scheme() != "data") qFatal("Unexpected account POST");
                continue;
            }
            url.setPath("/" + route + "/index.php");
            if (transport.last.url() != url || transport.last.rawHeader("arch") != "x86_64")
                qFatal("GET mismatch: %s", qPrintable(route));
            transport.post(req, QByteArray("content=example"));
            if (transport.last.url() != url || transport.op != QNetworkAccessManager::PostOperation ||
                transport.body != "content=example") qFatal("POST mismatch: %s", qPrintable(route));
        }
        removed ? ++disabled : ++active;
    }
    QHttpMultiPart form(QHttpMultiPart::FormDataType);
    QHttpPart part;
    part.setBody("multipart-test");
    form.append(part);
    const QString feedback = base + "COS_SoftWareCenter/software/feedback/add";
    transport.post(QNetworkRequest(QUrl(feedback)), &form);
    if (transport.last.url() != QUrl(feedback + "/index.php") || !transport.body.contains("multipart-test"))
        qFatal("Multipart mismatch");
    for (const auto &path : {"images_64/icon/1/42", "nfscdos/dists/3.0/InRelease",
                             "COS_SoftWareCenter/db/softcenterdbs.tar.gz"}) {
        QUrl url(base + path);
        transport.get(QNetworkRequest(url));
        if (transport.last.url() != url) qFatal("Static URL changed");
    }
    qInfo("PASS: %d API routes, %d disabled, POST, multipart, static URLs", active, disabled);
    return active && disabled == 5 ? EXIT_SUCCESS : EXIT_FAILURE;
}
