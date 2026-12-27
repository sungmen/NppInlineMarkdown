// SPDX-License-Identifier: GPL-3.0-or-later
// Unit tests for downloading images, with a small web server on this computer. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include <winsock2.h>
#include <ws2tcpip.h>

#include <gtest/gtest.h>

#include <atomic>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

#include "media/web.h"

namespace web = media::web;

namespace {

// Answers each request with what reply returns for its path
class Server {
public:
    explicit Server(std::function<std::string(const std::string&)> reply) : reply_(std::move(reply)) {
        WSADATA data{};
        WSAStartup(MAKEWORD(2, 2), &data);
        listener_ = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        int size = sizeof address;
        bind(listener_, reinterpret_cast<sockaddr*>(&address), size);
        listen(listener_, 50);
        getsockname(listener_, reinterpret_cast<sockaddr*>(&address), &size);
        url_ = L"http://127.0.0.1:" + std::to_wstring(ntohs(address.sin_port));
        thread_ = std::thread([this] {
            for (SOCKET s; (s = accept(listener_, nullptr, nullptr)) != INVALID_SOCKET;) workers_.emplace_back([this, s] { Serve(s); });
        });
    }
    ~Server() {
        closesocket(listener_);
        thread_.join();
        for (std::thread& worker : workers_) worker.join();
        WSACleanup();
    }
    std::wstring Url(const std::wstring& path) const { return url_ + path; }
    std::vector<std::string> Requests() {
        const std::lock_guard lock(mutex_);
        return requests_;
    }
    int most = 0;                    // requests at the same time

private:
    void Serve(SOCKET s) {
        std::string request;
        char buffer[4096];
        for (int n; request.find("\r\n\r\n") == std::string::npos && (n = recv(s, buffer, sizeof buffer, 0)) > 0;) request.append(buffer, static_cast<size_t>(n));
        {
            const std::lock_guard lock(mutex_);
            requests_.push_back(request);
            most = std::max(most, ++active_);
        }
        const size_t path = request.find(' ') + 1;
        const std::string answer = reply_(request.substr(path, request.find(' ', path) - path));
        for (size_t sent = 0; sent < answer.size();) {
            const int n = send(s, answer.data() + sent, static_cast<int>(std::min<size_t>(answer.size() - sent, 1 << 20)), 0);
            if (n <= 0) break;
            sent += static_cast<size_t>(n);
        }
        {
            const std::lock_guard lock(mutex_);
            --active_;
        }
        shutdown(s, SD_SEND);
        while (recv(s, buffer, sizeof buffer, 0) > 0) {}
        closesocket(s);
    }
    std::function<std::string(const std::string&)> reply_;
    SOCKET listener_ = INVALID_SOCKET;
    std::wstring url_;
    std::thread thread_;
    std::vector<std::thread> workers_;
    std::mutex mutex_;
    std::vector<std::string> requests_;
    int active_ = 0;
};

std::string Answer(const std::string& body, const std::string& headers = "", const std::string& status = "200 OK") {
    return "HTTP/1.1 " + status + "\r\nConnection: close\r\nContent-Length: " + std::to_string(body.size()) + "\r\n" + headers + "\r\n" + body;
}

class Web : public testing::Test {
protected:
    void SetUp() override { web::Init(GetModuleHandleW(nullptr), [] { ++g_changes; }); }
    void TearDown() override { web::Close(); }
    static void Pump(const std::function<bool()>& until, DWORD limit = 8000) {
        for (const ULONGLONG start = GetTickCount64(); !until() && GetTickCount64() - start < limit;) {
            MSG msg;
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT);
        }
    }
    static web::File Get(const std::wstring& url) {
        Pump([&] { return web::Find(url, true).state != web::State::Unknown; });
        return web::Find(url, false);
    }
    static int g_changes;
};
int Web::g_changes = 0;

}  // namespace

TEST_F(Web, I09_Download) {
    const std::string large(3'000'000, 'x');
    Server server([&](const std::string& path) { return Answer(path == "/large" ? large : "picture"); });
    const std::wstring url = server.Url(L"/\xAC00 b.png?a=1#c");
    EXPECT_EQ(web::Find(url, false).state, web::State::Unknown);
    Pump([] { return false; }, 200);
    EXPECT_TRUE(server.Requests().empty()) << "asked only whether it is there";
    const int before = g_changes;
    const web::File file = Get(url);
    ASSERT_EQ(file.state, web::State::Ready);
    EXPECT_EQ(*file.data, "picture");
    EXPECT_EQ(g_changes, before + 1);
    EXPECT_EQ(Get(server.Url(L"/large")).data->size(), large.size());
    Get(url);
    const auto requests = server.Requests();
    ASSERT_EQ(requests.size(), 2u) << "downloaded only once";
    EXPECT_TRUE(requests[0].starts_with("GET /%EA%B0%80%20b.png?a=1 HTTP/1.1")) << requests[0];
    // Forgotten when it is turned off.
    web::Clear();
    EXPECT_EQ(web::Find(url, false).state, web::State::Unknown);
    EXPECT_NE(Get(url).number, file.number);
}

TEST_F(Web, I09_NothingPersonalIsSent) {
    Server server([](const std::string& path) {
        if (path == "/a") return Answer("", "Set-Cookie: id=1; Path=/\r\nLocation: /b\r\n", "302 Found");
        if (path == "/login") return Answer("", "WWW-Authenticate: Negotiate\r\nWWW-Authenticate: NTLM\r\n", "401 Unauthorized");
        return Answer("picture", "Set-Cookie: id=2; Path=/\r\n");
    });
    EXPECT_EQ(Get(server.Url(L"/a")).state, web::State::Ready) << "redirect";
    EXPECT_EQ(Get(server.Url(L"/c")).state, web::State::Ready);
    EXPECT_EQ(Get(server.Url(L"/login")).state, web::State::Failed);
    const auto requests = server.Requests();
    EXPECT_EQ(requests.size(), 4u);
    for (const std::string& request : requests)
        for (const char* header : {"\r\nCookie:", "\r\nAuthorization:", "\r\nReferer:"}) EXPECT_EQ(request.find(header), std::string::npos) << request;
}

TEST_F(Web, I09_Failures) {
    Server server([](const std::string& path) {
        if (path == "/missing") return Answer("no", "", "404 Not Found");
        if (path == "/empty") return Answer("");
        if (path == "/cut") return std::string("HTTP/1.1 200 OK\r\nContent-Length: 100\r\n\r\nabc");
        if (path == "/size") return Answer(std::string(web::kMaxSize, 'x'));
        return Answer(std::string(web::kMaxSize + 1, 'x'));
    });
    for (const wchar_t* path : {L"/missing", L"/empty", L"/cut", L"/toolarge"}) EXPECT_EQ(Get(server.Url(path)).state, web::State::Failed) << path;
    EXPECT_EQ(Get(server.Url(L"/size")).state, web::State::Ready);
    for (const wchar_t* address : {L"http://127.0.0.1:1/a", L"http://", L"x"}) EXPECT_EQ(Get(address).state, web::State::Failed) << address;
}

TEST_F(Web, I09_SeveralAtOnceAndStopping) {
    std::atomic<bool> wait = true;
    Server server([&](const std::string&) {
        for (int i = 0; wait && i < 500; ++i) Sleep(10);
        return Answer("picture");
    });
    for (int i = 0; i < 20; ++i) web::Find(server.Url(L"/" + std::to_wstring(i)), true);
    Pump([&] { return server.Requests().size() >= 6; });
    Pump([] { return false; }, 200);
    EXPECT_EQ(server.Requests().size(), 6u) << "one slow server must not hold up the others, but do not start too many";
    const ULONGLONG start = GetTickCount64();
    web::Close();
    EXPECT_LT(GetTickCount64() - start, 1000u) << "waited for the server";
    web::Init(GetModuleHandleW(nullptr), [] {});
    wait = false;
    for (int i = 0; i < 20; ++i) web::Find(server.Url(L"/x" + std::to_wstring(i)), true);
    Pump([&] {
        for (int i = 0; i < 20; ++i)
            if (web::Find(server.Url(L"/x" + std::to_wstring(i)), false).state != web::State::Ready) return false;
        return true;
    });
    EXPECT_EQ(web::Find(server.Url(L"/x19"), false).state, web::State::Ready);
    EXPECT_LE(server.most, 12);
}
