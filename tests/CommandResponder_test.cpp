#include <gtest/gtest.h>
#include "CommandListModel.h"
#include "CommandResponder.h"
#include "OllamaClient.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QTimer>
#include <map>
#include <vector>

namespace {

bool waitFor(const std::function<bool()>& condition) {
    QElapsedTimer timer;
    timer.start();
    while (!condition() && timer.elapsed() < 3000)
        QTest::qWait(5);
    return condition();
}

class TestServer : public QObject {
public:
    TestServer() {
        connect(&server, &QTcpServer::newConnection, this, [this]() {
            while (auto* socket = server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
                    auto& data = buffers[socket];
                    data += socket->readAll();
                    const auto end = data.indexOf("\r\n\r\n");
                    if (end < 0)
                        return;
                    const auto headers = data.left(end).split('\n');
                    int length = -1;
                    for (const auto& header : headers) {
                        if (header.toLower().startsWith("content-length:"))
                            length = header.mid(header.indexOf(':') + 1).trimmed().toInt();
                    }
                    if (length < 0 || data.size() < end + 4 + length)
                        return;
                    requests.push_back({socket, data.left(end), data.mid(end + 4, length)});
                    disconnect(socket, &QTcpSocket::readyRead, this, nullptr);
                });
            }
        });
    }

    struct Request {
        QTcpSocket* socket;
        QByteArray headers;
        QByteArray body;
    };

    bool listen() { return server.listen(QHostAddress::LocalHost); }
    std::string url() const {
        return "http://127.0.0.1:" + std::to_string(server.serverPort());
    }
    void respond(std::size_t request, const QByteArray& body, bool split = false) {
        auto* socket = requests.at(request).socket;
        const QByteArray headers = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                                 + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n";
        const auto half = split ? body.size() / 2 : body.size();
        socket->write(headers + body.left(half));
        if (split) {
            QTimer::singleShot(30, socket, [socket, body, half]() {
                socket->write(body.mid(half));
                socket->disconnectFromHost();
            });
        } else {
            socket->disconnectFromHost();
        }
    }

    QTcpServer server;
    std::map<QTcpSocket*, QByteArray> buffers;
    std::vector<Request> requests;
};

int completed(magneto::CommandListModel& model, const QString& text) {
    const int id = model.startCommand();
    model.segmentQueued(id);
    model.endCommand(id, false);
    model.segmentReady(id, text);
    return id;
}

QString role(const magneto::CommandListModel& model, int row, int role) {
    return model.data(model.index(row, 0), role).toString();
}

class CommandResponderTest : public ::testing::Test {
protected:
    int argc = 1;
    char name[23] = "command-responder-test";
    char* argv[2] = {name, nullptr};
    QCoreApplication app{argc, argv};
};

} // namespace

TEST_F(CommandResponderTest, SendsFinishedCommandsAndMatchesOutOfOrderReplies) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::OllamaClient client(server.url());
    magneto::CommandListModel commands;
    magneto::CommandResponder responder(&commands, &client, "test-model");
    const int first = commands.startCommand();
    commands.segmentQueued(first);
    commands.segmentQueued(first);
    commands.endCommand(first, false);
    commands.segmentReady(first, "Open");
    EXPECT_TRUE(server.requests.empty());
    commands.segmentReady(first, "settings [noise]");
    completed(commands, "What time?");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 2; }));
    EXPECT_TRUE(server.requests[0].headers.startsWith("POST /api/chat "));
    const auto request = magneto::OllamaClient::JSON::parse(server.requests[0].body.toStdString());
    EXPECT_EQ(request["model"], "test-model");
    EXPECT_EQ(request["stream"], false);
    EXPECT_EQ(request["messages"][0]["role"], "user");
    EXPECT_EQ(request["messages"][0]["content"], "Open settings");
    EXPECT_EQ(role(commands, 0, magneto::CommandListModel::ResponseStateRole), "Waiting for Ollama...");
    server.respond(1, R"({"message":{"role":"assistant","content":"Second reply"}})");
    ASSERT_TRUE(waitFor([&]() { return role(commands, 1, magneto::CommandListModel::ResponseRole) == "Second reply"; }));
    server.respond(0, R"({"message":{"role":"assistant","content":"First reply"}})", true);
    ASSERT_TRUE(waitFor([&]() { return role(commands, 0, magneto::CommandListModel::ResponseRole) == "First reply"; }));
    EXPECT_EQ(role(commands, 0, magneto::CommandListModel::ResponseStateRole), "Response");
}

TEST_F(CommandResponderTest, SkipsInterruptedFailedAndNoiseCommandsAndIgnoresOldReplies) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::OllamaClient client(server.url());
    magneto::CommandListModel commands;
    magneto::CommandResponder responder(&commands, &client, "test-model");
    int id = commands.startCommand();
    commands.segmentQueued(id);
    commands.endCommand(id, true);
    commands.segmentReady(id, "Interrupted");
    id = commands.startCommand();
    commands.segmentQueued(id);
    commands.segmentRejected(id, "Transcription error");
    commands.endCommand(id, false);
    completed(commands, "[noise]");
    QTest::qWait(50);
    EXPECT_TRUE(server.requests.empty());
    completed(commands, "Old command");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    commands.clear();
    completed(commands, "New command");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 2; }));
    server.respond(0, R"({"message":{"content":"Old reply"}})");
    QTest::qWait(50);
    EXPECT_EQ(role(commands, 0, magneto::CommandListModel::ResponseRole), "");
    server.respond(1, R"({"message":{"content":"New reply"}})");
    ASSERT_TRUE(waitFor([&]() { return role(commands, 0, magneto::CommandListModel::ResponseRole) == "New reply"; }));
}

TEST_F(CommandResponderTest, ReportsMalformedResponsesAndConnectionErrors) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::OllamaClient client(server.url());
    magneto::CommandListModel commands;
    magneto::CommandResponder responder(&commands, &client, "test-model");
    completed(commands, "First");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    server.respond(0, R"({"message":{"content":42}})");
    ASSERT_TRUE(waitFor([&]() { return role(commands, 0, magneto::CommandListModel::ResponseStateRole) == "Ollama error"; }));
    EXPECT_TRUE(role(commands, 0, magneto::CommandListModel::ResponseRole).contains("Invalid"));
    server.server.close();
    completed(commands, "Second");
    ASSERT_TRUE(waitFor([&]() { return role(commands, 1, magneto::CommandListModel::ResponseStateRole) == "Ollama error"; }));
    EXPECT_FALSE(role(commands, 1, magneto::CommandListModel::ResponseRole).isEmpty());
}
