#include "OAIOauth.h"

namespace OpenAPI {

/*
 * Base class to perform oauth2 flows
 *
 */


void OauthBase::onFinish(QNetworkReply *rep)
{
    rep->deleteLater();
    const int status = rep->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (rep->error() != QNetworkReply::NoError || status < 200 || status >= 300) {
        return;
    }
    QJsonDocument document = QJsonDocument::fromJson(rep->readAll());
    QJsonObject rootObj = document.object();
    QString token = rootObj.value("access_token").toString();
    if (token.isEmpty()) {
        return;
    }
    QString scope = rootObj.value("scope").toString();
    QString type = rootObj.value("token_type").toString();
    int expiresIn = rootObj.value("expires_in").toInt();
    addToken(oauthToken(token, expiresIn, scope, type));
}

oauthToken OauthBase::getToken(QString scope)
{
    auto tokenIt = m_oauthTokenMap.find(scope);
    return tokenIt != m_oauthTokenMap.end() ? tokenIt.value() : oauthToken();
}

void OauthBase::addToken(oauthToken token)
{
    m_oauthTokenMap.insert(token.getScope(),token);
    emit tokenReceived();

}

void OauthBase::removeToken(QString scope)
{
    m_oauthTokenMap.remove(scope);
}

/*
 * Class to perform the authorization code flow
 *
 */

OauthCode::OauthCode(QObject *parent) : OauthBase(parent){}

void OauthCode::link() {
    if (m_linked) {
        return;
    }
    m_linked = true;
    connect(&m_server, SIGNAL(dataReceived(QMap<QString,QString>)), this, SLOT(onVerificationReceived(QMap<QString,QString>)));
    connect(this, SIGNAL(authenticationNeeded()), this, SLOT(authenticationNeededCallback()));
    connect(this, SIGNAL(tokenReceived()), &m_server, SLOT(stop()));
}

void OauthCode::unlink() {
    m_linked = false;
    disconnect(this,0,0,0);
    disconnect(&m_server,0,0,0);
}

void OauthCode::setVariables(QString authUrl, QString tokenUrl, QString scope, QString state, QString redirectUri, QString clientId, QString clientSecret, QString accessType){

    m_authUrl = QUrl(authUrl);
    m_tokenUrl = QUrl(tokenUrl);
    m_scope = scope;
    m_accessType = accessType;
    m_state = state;
    m_redirectUri = redirectUri;
    m_clientId = clientId;
    m_clientSecret = clientSecret;

}

void OauthCode::authenticationNeededCallback()
{
    if (m_state.isEmpty()) {
        return;
    }
    m_server.start();
    if (!m_server.isListening()) {
        return;
    }
    QUrl authorization = m_authUrl;
    QUrlQuery query(authorization);
    query.addQueryItem("scope", m_scope);
    if (!m_accessType.isEmpty()) {
        query.addQueryItem("access_type", m_accessType);
    }
    query.addQueryItem("response_type", "code");
    query.addQueryItem("state", m_state);
    query.addQueryItem("redirect_uri", m_redirectUri);
    query.addQueryItem("client_id", m_clientId);
    authorization.setQuery(query);
    if (!QDesktopServices::openUrl(authorization)) {
        m_server.stop();
    }
}

void OauthCode::onVerificationReceived(const QMap<QString, QString> response) {

        const QString code = response.value("code");
        if (code.isEmpty() || m_state.isEmpty() || response.value("state") != m_state) {
            return;
        }
        m_state.clear();
        m_server.stop();

        //create query with the required fields
        QUrlQuery postData;
        postData.addQueryItem("grant_type", "authorization_code");
        postData.addQueryItem("client_id", m_clientId);
        postData.addQueryItem("client_secret", m_clientSecret);
        postData.addQueryItem("code", code);
        postData.addQueryItem("redirect_uri", m_redirectUri);
        QNetworkAccessManager * manager = new QNetworkAccessManager(this);

        QNetworkRequest request(m_tokenUrl);
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                             QNetworkRequest::ManualRedirectPolicy);

        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");

        connect(manager, SIGNAL(finished(QNetworkReply *)), this, SLOT(onFinish(QNetworkReply *)));

        manager->post(request, postData.query(QUrl::FullyEncoded).toUtf8().replace("+", "%2B"));
}

/*
 * Class to perform the implicit flow
 *
 */

OauthImplicit::OauthImplicit(QObject *parent) : OauthBase(parent){}

void OauthImplicit::link() {
    if (m_linked) {
        return;
    }
    m_linked = true;
    connect(&m_server, SIGNAL(dataReceived(QMap<QString,QString>)), this, SLOT(ImplicitTokenReceived(QMap<QString,QString>)));
    connect(this, SIGNAL(authenticationNeeded()), this, SLOT(authenticationNeededCallback()));
    connect(this, SIGNAL(tokenReceived()), &m_server, SLOT(stop()));
}

void OauthImplicit::unlink() {
    m_linked = false;
     disconnect(this,0,0,0);
     disconnect(&m_server,0,0,0);
}

void OauthImplicit::setVariables(QString authUrl, QString scope, QString state, QString redirectUri, QString clientId, QString accessType){

    m_authUrl = QUrl(authUrl);
    m_scope = scope;
    m_accessType = accessType;
    m_state = state;
    m_redirectUri = redirectUri;
    m_clientId = clientId;

}

void OauthImplicit::authenticationNeededCallback()
{
    if (m_state.isEmpty()) {
        return;
    }
    m_server.start();
    if (!m_server.isListening()) {
        return;
    }
    QUrl authorization = m_authUrl;
    QUrlQuery query(authorization);
    query.addQueryItem("scope", m_scope);
    if (!m_accessType.isEmpty()) {
        query.addQueryItem("access_type", m_accessType);
    }
    query.addQueryItem("response_type", "token");
    query.addQueryItem("state", m_state);
    query.addQueryItem("redirect_uri", m_redirectUri);
    query.addQueryItem("client_id", m_clientId);
    authorization.setQuery(query);
    if (!QDesktopServices::openUrl(authorization)) {
        m_server.stop();
    }
}

void OauthImplicit::ImplicitTokenReceived(const QMap<QString, QString> response)
{
    const QString token = response.value("access_token");
    if (token.isEmpty() || m_state.isEmpty() || response.value("state") != m_state) {
        return;
    }
    m_state.clear();
    QString scope = response.value("scope");
    QString type = response.value("token_type");
    int expiresIn = response.value("expires_in").toInt();
    addToken(oauthToken(token, expiresIn, scope, type));
}


/*
 * Class to perform the client credentials flow
 *
 */
OauthCredentials::OauthCredentials(QObject *parent) : OauthBase(parent){}
void OauthCredentials::link() {
    if (m_linked) {
        return;
    }
    m_linked = true;
    connect(this, SIGNAL(authenticationNeeded()), this, SLOT(authenticationNeededCallback()));
}

void OauthCredentials::unlink() {
    m_linked = false;
    disconnect(this,0,0,0);
}

void OauthCredentials::setVariables(QString tokenUrl, QString scope, QString clientId, QString clientSecret){

    m_tokenUrl = QUrl(tokenUrl);
    m_scope = scope;
    m_clientId = clientId;
    m_clientSecret = clientSecret;

}

void OauthCredentials::authenticationNeededCallback()
{
    //create query with the required fields
    QUrlQuery postData;
    postData.addQueryItem("grant_type", "client_credentials");
    postData.addQueryItem("client_id", m_clientId);
    postData.addQueryItem("client_secret", m_clientSecret);
    postData.addQueryItem("scope", m_scope);
    QNetworkAccessManager * manager = new QNetworkAccessManager(this);

    QNetworkRequest request(m_tokenUrl);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);

    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");

    connect(manager, SIGNAL(finished(QNetworkReply *)), this, SLOT(onFinish(QNetworkReply *)));

    manager->post(request, postData.query(QUrl::FullyEncoded).toUtf8().replace("+", "%2B"));
}

/*
 * Class to perform the resource owner password flow
 *
 */
OauthPassword::OauthPassword(QObject *parent) : OauthBase(parent){}
void OauthPassword::link() {
    if (m_linked) {
        return;
    }
    m_linked = true;
    connect(this, SIGNAL(authenticationNeeded()), this, SLOT(authenticationNeededCallback()));
}

void OauthPassword::unlink() {
    m_linked = false;
    disconnect(this,0,0,0);
}

void OauthPassword::setVariables(QString tokenUrl, QString scope, QString clientId, QString clientSecret, QString username, QString password){

    m_tokenUrl = QUrl(tokenUrl);
    m_scope = scope;
    m_clientId = clientId;
    m_clientSecret = clientSecret;
    m_username = username;
    m_password = password;

}
void OauthPassword::authenticationNeededCallback()
{
    //create query with the required fields
    QUrlQuery postData;
    postData.addQueryItem("grant_type", "password");
    postData.addQueryItem("username", m_username);
    postData.addQueryItem("password", m_password);
    postData.addQueryItem("client_id", m_clientId);
    postData.addQueryItem("client_secret", m_clientSecret);
    postData.addQueryItem("scope", m_scope);
    QNetworkAccessManager * manager = new QNetworkAccessManager(this);

    QNetworkRequest request(m_tokenUrl);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);

    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");

    connect(manager, SIGNAL(finished(QNetworkReply *)), this, SLOT(onFinish(QNetworkReply *)));

    manager->post(request, postData.query(QUrl::FullyEncoded).toUtf8().replace("+", "%2B"));
}


/*
 * Class that provides a simple reply server
 *
 */

ReplyServer::ReplyServer(QObject *parent) : QTcpServer(parent)
{
      connect(this, SIGNAL(newConnection()), this, SLOT(onConnected()));
      m_reply ="you can close this window now!";
}

void ReplyServer::start()
{
    if (!isListening() && !listen(QHostAddress::LocalHost, 9999)) {
        qWarning() << "Could not start the OAuth callback server on loopback port 9999";
    }
}

void ReplyServer::stop()
{
    QTcpServer::close();
}

void ReplyServer::onConnected()
{
    QTcpSocket *socket = nextPendingConnection();
    if (!socket) {
        return;
    }
    socket->setReadBufferSize(16384);
    connect(socket, &QTcpSocket::readyRead, this, &ReplyServer::read);
    connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    QTimer::singleShot(10000, socket, &QTcpSocket::close);
}

void ReplyServer::read()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket || !socket->canReadLine()) {
        return;
    }
    disconnect(socket, &QTcpSocket::readyRead, this, &ReplyServer::read);
    const auto request = socket->readLine().trimmed().split(' ');
    if (request.size() != 3 || request[0] != "GET" || !request[1].startsWith('/')) {
        socket->close();
        return;
    }
    const QUrlQuery query(QUrl::fromEncoded(request[1]));
    QMap<QString, QString> queryParams;
    const auto items = query.queryItems(QUrl::FullyDecoded);
    for (const auto &item : items) {
        if (queryParams.contains(item.first)) {
            socket->close();
            return;
        }
        queryParams.insert(item.first, item.second);
    }

    QTextStream os(socket);
                     os.setAutoDetectUnicode(true);
                     os << "HTTP/1.0 200 Ok\r\n"
                         "Content-Type: text/html; charset=\"utf-8\"\r\n"
                         "\r\n"
                        <<"<!DOCTYPE html>\
                        <html>\
                        <head>\
                        <script>\
                        window.onload = function hashFunction() {\
                             var query = location.hash.substr(1);\
                             if (query != \"\") {\
                                 var xhttp = new XMLHttpRequest();\
                                 xhttp.open(\"GET\", \"/?\" + query, true);\
                                 xhttp.send();\
                             }\
                        }\
                        </script>\
                        </head>\
                        <body>\
                        <h2>You can close this window now!</h2>\
                        </body>\
                        </html>";

    os.flush();
    socket->disconnectFromHost();
    if (!queryParams.value("state").isEmpty()) {
        emit dataReceived(queryParams);
    }
}

} // namespace OpenAPI
