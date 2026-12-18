// Streameowr remote control: a tiny web server on this computer only, OFF by default.
// It listens on 127.0.0.1 and nowhere else. Every request needs the secret token in an Authorization header.
// A web page cannot send that header to another site without asking first (the browser's "preflight"), and this server never
// answers that question, so a web page can not press buttons. Requests that carry an Origin header, or that name another host
// (DNS rebinding), are refused too. It can switch scenes and report the status. It can not start or stop a stream.
#pragma once
#include "Engine.h"
#include <random>
namespace smw {
struct Remote : Thread {
    Remote() : Thread("Streameowr remote") {}
    ~Remote() override { end(); }
    // method, path (with any ?query) -> JSON body, sets the status code. Runs on the message thread.
    std::function<String(const String&, const String&, int&)> handle;
    bool direct = false;   // self test only: answer on the server thread, because the test holds the message thread
    String token, error; int port = 0;
    std::shared_ptr<std::atomic<bool>> open = std::make_shared<std::atomic<bool>>(false);

    static String newToken() { std::random_device rd; String t; for (int i = 0; i < 4; ++i) t << String::toHexString((int) rd()).paddedLeft('0', 8); return t.toLowerCase().substring(0, 32); }
    static bool same(const String& a, const String& b) { int d = a.length() ^ b.length(); for (int i = 0; i < jmin(a.length(), b.length()); ++i) d |= (int) a[i] ^ (int) b[i]; return d == 0; }

    bool begin(int p, const String& tk) {
        end(); if (tk.length() < 16) { error = "the token is too short"; return false; }
        token = tk; open = std::make_shared<std::atomic<bool>>(true);
        if (! sock.createListener(p, "127.0.0.1")) { open->store(false); error = "port " + String(p) + " is busy"; return false; }
        port = p; error = {}; startThread(); return true; }
    void end() { if (open) open->store(false); sock.close(); stopThread(4000); }
    bool running() const { return isThreadRunning(); }

    void run() override {
        while (! threadShouldExit()) {
            std::unique_ptr<StreamingSocket> c(sock.waitForNextConnection());
            if (c == nullptr) { if (threadShouldExit() || ! sock.isConnected()) break; wait(20); continue; }
            answer(*c); c->close(); } }

private:
    StreamingSocket sock;
    static const char* statusText(int s) { switch (s) { case 200: return "OK"; case 400: return "Bad Request"; case 401: return "Unauthorized"; case 403: return "Forbidden"; case 404: return "Not Found"; case 405: return "Method Not Allowed"; default: return "Service Unavailable"; } }

    String ask(const String& m, const String& path, int& status) {
        if (direct) { status = 200; return handle ? handle(m, path, status) : String("{}"); }
        struct R { WaitableEvent ev; String body; int status = 503; };
        auto r = std::make_shared<R>(); auto h = handle; auto o = open;
        MessageManager::callAsync([r, h, o, m, path] { if (o->load() && h) r->body = h(m, path, r->status); r->ev.signal(); });
        if (! r->ev.wait(4000)) { status = 503; return "{\"error\":\"busy\"}"; }
        status = r->status; return r->body.isEmpty() ? String("{}") : r->body; }

    void answer(StreamingSocket& c) {
        String req; char buf[1024]; const auto t0 = Time::getMillisecondCounter();
        while (req.length() < 8192 && ! req.contains("\r\n\r\n") && Time::getMillisecondCounter() - t0 < 2000 && ! threadShouldExit()) {
            if (c.waitUntilReady(true, 200) != 1) continue; const int n = c.read(buf, (int) sizeof buf - 1, false); if (n <= 0) break; req += String::fromUTF8(buf, n); }
        int status = 400; String body = "{\"error\":\"bad request\"}";
        if (req.contains("\r\n\r\n")) {
            const StringArray lines = StringArray::fromLines(req.upToFirstOccurrenceOf("\r\n\r\n", false, false));
            const StringArray first = StringArray::fromTokens(lines[0], " ", "");
            String host, auth; bool browser = false;
            for (int i = 1; i < lines.size(); ++i) { const String k = lines[i].upToFirstOccurrenceOf(":", false, false).trim().toLowerCase(), v = lines[i].fromFirstOccurrenceOf(":", false, false).trim();
                if (k == "host") host = v.toLowerCase(); else if (k == "authorization") auth = v; else if (k == "origin" || k == "sec-fetch-site" || k == "sec-fetch-mode") browser = true; }
            const String m = first[0].toUpperCase(), target = first[1];
            const bool hostOk = host == "127.0.0.1:" + String(port) || host == "localhost:" + String(port) || host == "127.0.0.1" || host == "localhost";
            if (first.size() < 3 || ! target.startsWithChar('/')) { status = 400; }
            else if (browser || ! hostOk) { status = 403; body = "{\"error\":\"refused\"}"; }
            else if (! auth.startsWithIgnoreCase("Bearer ") || ! same(auth.substring(7).trim(), token)) { Thread::sleep(150); status = 401; body = "{\"error\":\"token missing or wrong\"}"; }
            else if (m != "GET" && m != "POST") { status = 405; body = "{\"error\":\"use GET or POST\"}"; }
            else body = ask(m, target, status); }
        const String out = "HTTP/1.1 " + String(status) + " " + statusText(status) + "\r\nContent-Type: application/json\r\nCache-Control: no-store\r\nContent-Length: " + String((int) body.getNumBytesAsUTF8()) + "\r\nConnection: close\r\n\r\n" + body;
        c.write(out.toRawUTF8(), (int) out.getNumBytesAsUTF8()); }
};
}
