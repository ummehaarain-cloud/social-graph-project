// ══════════════════════════════════════════════════════════════
//  server.cpp — HTTP/JSON API layer over the existing SocialGraph
//  backend (graph.h / graph.cpp). No DSA logic is changed here;
//  this file only exposes it over HTTP so a web frontend can call it.
// ══════════════════════════════════════════════════════════════
#include "httplib.h"
#include "json.hpp"
#include "graph.h"
#include <iostream>

using json = nlohmann::json;
using namespace std;

// ── Helpers: convert between User <-> JSON ──
json userToJson(const User& u) {
    return json{
        {"name", u.name},
        {"email", u.email},
        {"age", u.age},
        {"interests", u.interests}
    };
}

// Allow the browser (running on a different origin/file) to call us
void setCors(httplib::Response& res) {
    res.set_header("Access-Control-Allow-Origin", "*");
    res.set_header("Access-Control-Allow-Methods", "GET, POST, DELETE, OPTIONS");
    res.set_header("Access-Control-Allow-Headers", "Content-Type");
}

int main() {
    SocialGraph g;

    cout << "[INFO] Loading users from users.txt...\n";
    g.loadUsersFromFile("users.txt");

    // Same demo friendships as original main.cpp
    g.addFriendship("Alice",   "Bob");
    g.addFriendship("Alice",   "Charlie");
    g.addFriendship("Bob",     "Diana");
    g.addFriendship("Bob",     "Eve");
    g.addFriendship("Charlie", "Frank");
    g.addFriendship("Diana",   "Eve");
    g.addFriendship("Eve",     "Frank");

    httplib::Server svr;

    // Serve the frontend (index.html, style.css, app.js) from ./public
    svr.set_mount_point("/", "./public");

    // Handle CORS preflight
    svr.Options(R"(.*)", [](const httplib::Request&, httplib::Response& res) {
        setCors(res);
    });

    // ── GET /api/users — all users ──
    svr.Get("/api/users", [&](const httplib::Request&, httplib::Response& res) {
        setCors(res);
        json arr = json::array();
        for (auto& [name, u] : g.getUsers()) arr.push_back(userToJson(u));
        res.set_content(arr.dump(), "application/json");
    });

    // ── GET /api/user/{name} — single user + friends ──
    svr.Get(R"(/api/user/([^/]+))", [&](const httplib::Request& req, httplib::Response& res) {
        setCors(res);
        string name = req.matches[1];
        User* u = g.searchUser(name);
        if (!u) { res.status = 404; res.set_content(json{{"error","User not found"}}.dump(), "application/json"); return; }
        json j = userToJson(*u);
        j["friends"] = g.getAdjList().at(name);
        j["friendCount"] = g.getFriendCount(name);
        res.set_content(j.dump(), "application/json");
    });

    // ── POST /api/user — add new user  { name, email, age, interests: [] } ──
    svr.Post("/api/user", [&](const httplib::Request& req, httplib::Response& res) {
        setCors(res);
        json body = json::parse(req.body, nullptr, false);
        if (body.is_discarded()) { res.status = 400; return; }
        User u;
        u.name  = body.value("name", "");
        u.email = body.value("email", "");
        u.age   = body.value("age", 0);
        if (body.contains("interests"))
            u.interests = body["interests"].get<vector<string>>();

        if (g.searchUser(u.name)) {
            res.status = 409;
            res.set_content(json{{"error","User already exists"}}.dump(), "application/json");
            return;
        }
        g.addUser(u);
        res.set_content(userToJson(u).dump(), "application/json");
    });

    // ── GET /api/graph — full adjacency list (for graph visualization) ──
    svr.Get("/api/graph", [&](const httplib::Request&, httplib::Response& res) {
        setCors(res);
        json nodes = json::array();
        for (auto& [name, u] : g.getUsers()) nodes.push_back(name);

        json edges = json::array();
        set<pair<string,string>> seen;
        for (auto& [name, friends] : g.getAdjList()) {
            for (auto& f : friends) {
                pair<string,string> key = name < f ? make_pair(name,f) : make_pair(f,name);
                if (seen.count(key)) continue;
                seen.insert(key);
                edges.push_back(json{
                    {"a", key.first},
                    {"b", key.second},
                    {"weight", g.getFriendshipWeight(key.first, key.second)}
                });
            }
        }
        res.set_content(json{{"nodes", nodes}, {"edges", edges}}.dump(), "application/json");
    });

    // ── POST /api/friendship  { a, b } ──
    svr.Post("/api/friendship", [&](const httplib::Request& req, httplib::Response& res) {
        setCors(res);
        json body = json::parse(req.body, nullptr, false);
        if (body.is_discarded()) { res.status = 400; return; }
        string a = body.value("a", ""), b = body.value("b", "");
        bool ok = g.addFriendship(a, b);
        res.set_content(json{{"success", ok}}.dump(), "application/json");
    });

    // ── DELETE /api/friendship  { a, b } ──
    svr.Delete("/api/friendship", [&](const httplib::Request& req, httplib::Response& res) {
        setCors(res);
        json body = json::parse(req.body, nullptr, false);
        if (body.is_discarded()) { res.status = 400; return; }
        string a = body.value("a", ""), b = body.value("b", "");
        bool ok = g.removeFriendship(a, b);
        res.set_content(json{{"success", ok}}.dump(), "application/json");
    });

    // ── POST /api/weight  { a, b, weight } ──
    svr.Post("/api/weight", [&](const httplib::Request& req, httplib::Response& res) {
        setCors(res);
        json body = json::parse(req.body, nullptr, false);
        if (body.is_discarded()) { res.status = 400; return; }
        string a = body.value("a", ""), b = body.value("b", "");
        int w = body.value("weight", 1);
        bool ok = g.setFriendshipWeight(a, b, w);
        res.set_content(json{{"success", ok}}.dump(), "application/json");
    });

    // ── GET /api/bfs/{name} ──
    svr.Get(R"(/api/bfs/([^/]+))", [&](const httplib::Request& req, httplib::Response& res) {
        setCors(res);
        string name = req.matches[1];
        vector<string> result = g.bfsTraversal(name);
        res.set_content(json(result).dump(), "application/json");
    });

    // ── GET /api/recommendations/{name} ──
    svr.Get(R"(/api/recommendations/([^/]+))", [&](const httplib::Request& req, httplib::Response& res) {
        setCors(res);
        string name = req.matches[1];
        vector<pair<string,int>> recs = g.recommendFriends(name);
        json arr = json::array();
        for (auto& [n, c] : recs) arr.push_back(json{{"name", n}, {"mutualCount", c}});
        res.set_content(arr.dump(), "application/json");
    });

    // ── GET /api/mutual?a=X&b=Y ──
    svr.Get("/api/mutual", [&](const httplib::Request& req, httplib::Response& res) {
        setCors(res);
        string a = req.get_param_value("a"), b = req.get_param_value("b");
        vector<string> mutual = g.getMutualFriends(a, b);
        res.set_content(json(mutual).dump(), "application/json");
    });

    // ── GET /api/weighted/{name} ──
    svr.Get(R"(/api/weighted/([^/]+))", [&](const httplib::Request& req, httplib::Response& res) {
        setCors(res);
        string name = req.matches[1];
        const auto& friends = g.getAdjList().at(name);
        json arr = json::array();
        for (auto& f : friends) {
            int w = g.getFriendshipWeight(name, f);
            arr.push_back(json{{"name", f}, {"weight", w}, {"strength", g.getConnectionStrength(w)}});
        }
        res.set_content(arr.dump(), "application/json");
    });

    cout << "\n[INFO] Server running at http://localhost:8080\n";
    cout << "[INFO] Open that link in your browser to use the frontend.\n";
    svr.listen("0.0.0.0", 8080);
    return 0;
}
