#include "OAIAttributes.h"
#include "OAIConditionSetsApi.h"
#include "OAIElementsConfigsApi.h"
#include "OAIFullData.h"
#include "OAIHttpRequest.h"
#include "OAILocation_inner.h"
#include "OAIOauth.h"
#include "OAIResource_Id.h"
#include "OAISettings.h"
#include "OAIUserCreate.h"
#include "OAIUsersApi.h"
#include <QTemporaryDir>
#include <QtTest>

namespace {
using namespace OpenAPI;

class LocalServer final : public QTcpServer {
  public:
    QByteArray request;
    QByteArray status = "200 OK";
    QByteArray headers = "Content-Type: application/json\r\n";
    QByteArray body = R"({"key":"alice"})";
    bool echo = false;
    bool stalled = false;

    LocalServer() {
        setProxy(QNetworkProxy::NoProxy);
        connect(this, &QTcpServer::newConnection, this, [this] {
            auto *socket = nextPendingConnection();
            request.clear();
            connect(socket, &QTcpSocket::readyRead, socket, [this, socket] {
                request += socket->readAll();
                const auto end = request.indexOf("\r\n\r\n");
                if (stalled || end < 0) {
                    return;
                }
                const auto fields = request.left(end).toLower().split('\n');
                qint64 length = 0;
                for (const auto &field : fields) {
                    if (field.startsWith("content-length:")) {
                        length = field.mid(15).trimmed().toLongLong();
                    }
                }
                if (request.size() < end + 4 + length) {
                    return;
                }
                const auto data = echo ? request.mid(end + 4) : body;
                socket->write("HTTP/1.1 " + status + "\r\n" + headers + "Connection: close\r\n" +
                              "Content-Length: " + QByteArray::number(data.size()) + "\r\n\r\n" +
                              data);
                socket->disconnectFromHost();
            });
        });
    }

    QUrl url() const {
        return QUrl(QStringLiteral("http://127.0.0.1:%1/gateway/").arg(serverPort()));
    }
};

class ClientTests final : public QObject {
    Q_OBJECT

  private slots:
    void initTestCase() { QNetworkProxy::setApplicationProxy(QNetworkProxy::NoProxy); }

    void userRoundTrip() {
        OAIUserCreate input;
        input.setKey("alice");
        const OAIUserCreate output(input.asJson());
        QCOMPARE(output.getKey(), QStringLiteral("alice"));
    }

    void freeFormProperties() {
        const QJsonObject source{{"region", "EU"}, {"enabled", true}};
        OAIAttributes attributes;
        QVERIFY(!attributes.isSet());
        attributes.fromJsonObject(source);
        QVERIFY(attributes.isSet());
        QCOMPARE(attributes.asJsonObject(), source);
        QCOMPARE(OAISettings(attributes.asJson()).asJsonObject(), source);
        QCOMPARE(OAIResource_Id(attributes.asJson()).asJsonObject(), source);
        QCOMPARE(OAILocation_inner(attributes.asJson()).asJsonObject(), source);
    }

    void nestedConditionSetRules() {
        const QString source = R"({"condition_set_rules":{"a":{"b":{"c":["alice","bob"]}}}})";
        OAIFullData data(source);
        QVERIFY(data.is_condition_set_rules_Set());
        const auto keys = data.getConditionSetRules()["a"]["b"]["c"];
        QCOMPARE(keys, QStringList({"alice", "bob"}));
        QCOMPARE(data.asJsonObject(), QJsonDocument::fromJson(source.toUtf8()).object());
        data.fromJson("{}");
        QVERIFY(data.getConditionSetRules().isEmpty());
        QVERIFY(!data.is_condition_set_rules_Set());
    }

    void userRequestAndCredentialRemoval() {
        LocalServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        OAIUsersApi api;
        api.setNewServerForAllOperations(server.url());
        api.setBearerToken("local-fixture");
        QSignalSpy success(&api, &OAIUsersApi::getUserSignal);
        api.getUser("project", "env", "a/b c");
        QVERIFY(success.wait(3000));
        const auto user = success.first().first().value<OAIUserRead>();
        QCOMPARE(user.getKey(), QStringLiteral("alice"));
        QVERIFY(server.request.startsWith("GET /gateway/v2/facts/project/env/users/a%2Fb%20c "));
        QVERIFY(server.request.toLower().contains("\r\nauthorization: bearer local-fixture\r\n"));
        api.setBearerToken("");
        api.getUser("project", "env", "alice");
        QVERIFY(success.wait(3000));
        QVERIFY(!server.request.toLower().contains("authorization:"));
    }

    void enumParameters() {
        LocalServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        OAIConditionSetsApi conditions;
        conditions.setNewServerForAllOperations(server.url());
        server.body = "[]";
        QSignalSpy listed(&conditions, &OAIConditionSetsApi::listConditionSetsSignal);
        conditions.listConditionSets("project", "env", OAIConditionSetType("userset"), 2);
        QVERIFY(listed.wait(3000));
        QVERIFY(server.request.contains("/condition_sets?type=userset&page=2 "));
        OAIElementsConfigsApi elements;
        elements.setNewServerForAllOperations(server.url());
        server.body = "{}";
        QSignalSpy retrieved(&elements, &OAIElementsConfigsApi::getElementsTypeConfigSignal);
        elements.getElementsTypeConfig("project", "env", OAIElementsType("audit_log"));
        QVERIFY(retrieved.wait(3000));
        QVERIFY(server.request.startsWith("GET /gateway/v2/elements/project/env/audit_log "));
    }

    void userError() {
        LocalServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        server.status = "404 Not Found";
        server.body = "{}";
        OAIUsersApi users;
        users.setNewServerForAllOperations(server.url());
        QSignalSpy failed(&users, &OAIUsersApi::getUserSignalE);
        QSignalSpy success(&users, &OAIUsersApi::getUserSignal);
        users.getUser("project", "env", "missing");
        QVERIFY(failed.wait(3000));
        QCOMPARE(success.count(), 0);
        QCOMPARE(failed.first()[1].toInt(), int(QNetworkReply::ContentNotFoundError));
    }

    void redirectRejected() {
        LocalServer server;
        LocalServer destination;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QVERIFY(destination.listen(QHostAddress::LocalHost));
        server.status = "307 Temporary Redirect";
        server.headers += "Location: " + destination.url().toEncoded() + "\r\n";
        OAIHttpRequestInput input(server.url().toString(), "GET");
        input.headers["Authorization"] = "Bearer local-fixture";
        OAIHttpRequestWorker worker;
        QSignalSpy finished(&worker, &OAIHttpRequestWorker::on_execution_finished);
        worker.execute(&input);
        QVERIFY(finished.wait(3000));
        QCOMPARE(worker.getHttpResponseCode(), 307);
        QCOMPARE(worker.error_type, QNetworkReply::ProtocolInvalidOperationError);
        QVERIFY(destination.request.isEmpty());
    }

    void attachmentUsesPrivateFile() {
        LocalServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        server.headers += "Content-Disposition: attachment; filename=\"report.json\"\r\n";
        QTemporaryDir root;
        QVERIFY(root.isValid());
        QFile existing(root.filePath("report.json"));
        QVERIFY(existing.open(QIODevice::WriteOnly));
        QCOMPARE(existing.write("original"), 8);
        existing.close();
        OAIHttpRequestInput input(server.url().toString(), "GET");
        OAIHttpRequestWorker worker;
        worker.setWorkingDirectory(root.path());
        QSignalSpy finished(&worker, &OAIHttpRequestWorker::on_execution_finished);
        worker.execute(&input);
        QVERIFY(finished.wait(3000));
        QCOMPARE(worker.error_type, QNetworkReply::NoError);
        const auto file = worker.getHttpFileElement("report.json");
        QVERIFY(file.isSet());
        QCOMPARE(QFileInfo(file.local_filename).absolutePath(), root.path());
        QCOMPARE(file.asByteArray(), server.body);
        QVERIFY(existing.open(QIODevice::ReadOnly));
        QCOMPARE(existing.readAll(), QByteArray("original"));
        server.headers = "Content-Disposition: attachment; filename\r\n";
        worker.execute(&input);
        QVERIFY(finished.wait(3000));
        QVERIFY(worker.getHttpFileElement().isSet());
        QVERIFY(!worker.getHttpFileElement("report.json").isSet());
        worker.setWorkingDirectory(root.filePath("missing"));
        worker.execute(&input);
        QVERIFY(finished.wait(3000));
        QCOMPARE(worker.error_type, QNetworkReply::UnknownContentError);
        QVERIFY(!worker.getHttpFileElement().isSet());
    }

    void compressedCreateUser() {
        LocalServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        server.echo = true;
        server.headers += "Content-Encoding: gzip\r\n";
        OAIUsersApi api;
        api.enableRequestCompression();
        api.enableResponseCompression();
        api.setNewServerForAllOperations(server.url());
        OAIUserCreate user;
        user.setKey("local-user");
        QSignalSpy success(&api, &OAIUsersApi::createUserSignal);
        api.createUser("project", "env", user);
        QVERIFY(success.wait(3000));
        QVERIFY(server.request.startsWith("POST /gateway/v2/facts/project/env/users "));
        QVERIFY(server.request.toLower().contains("content-encoding: gzip"));
        const auto returned = success.first().first().value<OAIUserRead>();
        QCOMPARE(returned.getKey(), user.getKey());
    }

    void compressedDeleteBody() {
        LocalServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        server.echo = true;
        server.headers += "Content-Encoding: gzip\r\n";
        OAIHttpRequestInput input(server.url().toString(), "DELETE");
        input.request_body = R"({"role":"viewer"})";
        OAIHttpRequestWorker worker;
        worker.setRequestCompressionEnabled(true);
        worker.setResponseCompressionEnabled(true);
        QSignalSpy finished(&worker, &OAIHttpRequestWorker::on_execution_finished);
        worker.execute(&input);
        QVERIFY(finished.wait(3000));
        QCOMPARE(worker.error_type, QNetworkReply::NoError);
        QCOMPARE(worker.response, input.request_body);
        QVERIFY(server.request.startsWith("DELETE "));
        QVERIFY(server.request.toLower().contains("content-encoding: gzip"));
    }

    void timeoutAndReuse() {
        LocalServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        server.stalled = true;
        OAIHttpRequestInput input(server.url().toString(), "GET");
        OAIHttpRequestWorker worker;
        worker.setTimeOut(50);
        QSignalSpy finished(&worker, &OAIHttpRequestWorker::on_execution_finished);
        worker.execute(&input);
        QVERIFY(finished.wait(3000));
        QCOMPARE(worker.error_type, QNetworkReply::TimeoutError);
        QCOMPARE(worker.getHttpResponseCode(), -1);
        worker.setTimeOut(2000);
        server.stalled = false;
        server.headers.clear();
        worker.execute(&input);
        QVERIFY(finished.wait(3000));
        QCOMPARE(finished.count(), 2);
        QCOMPARE(worker.response, server.body);
        QCOMPARE(worker.getHttpResponseCode(), 200);
    }

    void oauthStateSingleUse() {
        OauthImplicit flow;
        QVERIFY(!flow.linked());
        flow.link();
        QVERIFY(flow.linked());
        flow.setVariables({}, "read", "pending", {}, {});
        QSignalSpy success(&flow, &OauthImplicit::tokenReceived);
        QMap<QString, QString> reply{{"access_token", "fixture"}, {"scope", "read"}};
        flow.ImplicitTokenReceived(reply);
        reply["state"] = "unrelated";
        flow.ImplicitTokenReceived(reply);
        flow.ImplicitTokenReceived({{"state", "pending"}});
        QCOMPARE(success.count(), 0);
        reply["state"] = "pending";
        flow.ImplicitTokenReceived(reply);
        flow.ImplicitTokenReceived(reply);
        QCOMPARE(success.count(), 1);
        QCOMPARE(flow.getToken("read").getToken(), QStringLiteral("fixture"));
        flow.unlink();
        QVERIFY(!flow.linked());
    }

    void oauthAuthorizationCode() {
        LocalServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        OauthCode flow;
        flow.setVariables({}, server.url().toString(), {}, "pending", {}, "example", {});
        server.body = R"({"access_token":"fixture","scope":"read"})";
        QSignalSpy success(&flow, &OauthCode::tokenReceived);
        flow.onVerificationReceived({{"state", "unrelated"}, {"code", "ignored"}});
        flow.onVerificationReceived({{"state", "pending"}, {"code", "local+code"}});
        QVERIFY(success.wait(3000));
        QCOMPARE(success.count(), 1);
        QVERIFY(server.request.contains("code=local%2Bcode"));
        QCOMPARE(flow.getToken("read").getToken(), QStringLiteral("fixture"));
    }
};
} // namespace

QTEST_GUILESS_MAIN(ClientTests)
#include "client_tests.moc"
