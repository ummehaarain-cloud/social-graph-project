#include "graph.h"
#include <algorithm>
#include <queue>
#include <set>
using namespace std;

// ═══════════════════════════════════════════════
//          MEMBER 1 — User & Graph Management
// ═══════════════════════════════════════════════

bool SocialGraph::loadUsersFromFile(const string& filename) {
    ifstream file(filename);
    if (!file.is_open()) {
        cerr << "[ERROR] Cannot open file: " << filename << "\n";
        return false;
    }

    string line;
    int count = 0;
    while (getline(file, line)) {
        if (line.empty()) continue;

        stringstream ss(line);
        string token;
        User u;

        getline(ss, u.name,  ',');
        getline(ss, u.email, ',');

        string ageStr;
        getline(ss, ageStr, ',');
        u.age = stoi(ageStr);

        while (getline(ss, token, ','))
            u.interests.push_back(token);

        users[u.name]      = u;
        adjList[u.name]    = {};
        adjWeights[u.name] = {};
        count++;
    }

    file.close();
    cout << "[INFO] Loaded " << count << " users from " << filename << "\n";
    return true;
}

void SocialGraph::addUser(const User& u) {
    if (users.count(u.name)) {
        cout << "[WARN] User already exists: " << u.name << "\n";
        return;
    }
    users[u.name]      = u;
    adjList[u.name]    = {};
    adjWeights[u.name] = {};
    cout << "[OK] Added user: " << u.name << "\n";
}

bool SocialGraph::addFriendship(const string& a, const string& b) {
    if (!users.count(a)) { cerr << "[ERROR] User not found: " << a << "\n"; return false; }
    if (!users.count(b)) { cerr << "[ERROR] User not found: " << b << "\n"; return false; }
    if (a == b)          { cerr << "[ERROR] Cannot add self-friendship: " << a << "\n"; return false; }

    vector<string>& listA = adjList[a];
    if (find(listA.begin(), listA.end(), b) != listA.end()) {
        cout << "[WARN] Friendship already exists: " << a << " <-> " << b << "\n";
        return false;
    }
    adjList[a].push_back(b);
    adjList[b].push_back(a);

    // Default weight = 1 (weak connection)
    adjWeights[a][b] = 1;
    adjWeights[b][a] = 1;

    cout << "[OK] Friendship added: " << a << " <-> " << b << "\n";
    return true;
}

bool SocialGraph::removeFriendship(const string& a, const string& b) {
    if (!users.count(a) || !users.count(b)) {
        cerr << "[ERROR] One or both users not found.\n";
        return false;
    }
    vector<string>& listA = adjList[a];
    vector<string>::iterator itA = find(listA.begin(), listA.end(), b);
    if (itA == listA.end()) {
        cout << "[WARN] No friendship between " << a << " and " << b << "\n";
        return false;
    }
    listA.erase(itA);
    vector<string>& listB = adjList[b];
    vector<string>::iterator itB = find(listB.begin(), listB.end(), a);
    if (itB != listB.end()) listB.erase(itB);

    adjWeights[a].erase(b);
    adjWeights[b].erase(a);

    cout << "[OK] Friendship removed: " << a << " <-> " << b << "\n";
    return true;
}

User* SocialGraph::searchUser(const string& name) {
    map<string, User>::iterator it = users.find(name);
    if (it == users.end()) return nullptr;
    return &it->second;
}

void SocialGraph::displayUser(const string& name) const {
    map<string, User>::const_iterator it = users.find(name);
    if (it == users.end()) { cout << "[NOT FOUND] " << name << "\n"; return; }
    const User& u = it->second;
    cout << "  Name     : " << u.name  << "\n"
         << "  Email    : " << u.email << "\n"
         << "  Age      : " << u.age   << "\n";

    cout << "  Friends  : ";
    const vector<string>& friends = adjList.at(name);
    if (friends.empty()) cout << "(none)";
    else for (int i = 0; i < (int)friends.size(); i++) cout << friends[i] << "  ";
    cout << "\n";

    cout << "  Interests: ";
    for (int i = 0; i < (int)u.interests.size(); i++) cout << u.interests[i] << "  ";
    cout << "\n";
}

void SocialGraph::displayAllUsers() const {
    cout << "\n===== All Users (" << users.size() << ") =====\n";
    for (map<string, User>::const_iterator it = users.begin(); it != users.end(); ++it) {
        cout << "-------------------------------\n";
        displayUser(it->first);
    }
    cout << "===============================\n";
}

void SocialGraph::displayGraph() const {
    cout << "\n===== Adjacency List =====\n";
    for (map<string, vector<string>>::const_iterator it = adjList.begin(); it != adjList.end(); ++it) {
        cout << "  " << it->first << " --> ";
        if (it->second.empty()) cout << "(no friends)";
        else for (int i = 0; i < (int)it->second.size(); i++) cout << it->second[i] << "  ";
        cout << "\n";
    }
    cout << "==========================\n";
}

int SocialGraph::getUserCount() const { return (int)users.size(); }

int SocialGraph::getFriendCount(const string& name) const {
    map<string, vector<string>>::const_iterator it = adjList.find(name);
    if (it == adjList.end()) return -1;
    return (int)it->second.size();
}

// ═══════════════════════════════════════════════
//       MEMBER 2 — BFS & Friend Recommendation
// ═══════════════════════════════════════════════

// BFS from a starting user — returns all reachable users in BFS order
vector<string> SocialGraph::bfsTraversal(const string& startName) const {
    vector<string> result;
    if (!users.count(startName)) {
        cerr << "[ERROR] User not found: " << startName << "\n";
        return result;
    }

    set<string> visited;
    queue<string> q;

    visited.insert(startName);
    q.push(startName);

    while (!q.empty()) {
        string current = q.front();
        q.pop();
        result.push_back(current);

        const vector<string>& neighbors = adjList.at(current);
        for (int i = 0; i < (int)neighbors.size(); i++) {
            if (!visited.count(neighbors[i])) {
                visited.insert(neighbors[i]);
                q.push(neighbors[i]);
            }
        }
    }
    return result;
}

// Returns friends-of-friends (not already a direct friend, not self)
vector<string> SocialGraph::getFriendOfFriends(const string& name) const {
    vector<string> result;
    if (!users.count(name)) {
        cerr << "[ERROR] User not found: " << name << "\n";
        return result;
    }

    const vector<string>& directFriends = adjList.at(name);
    set<string> exclude(directFriends.begin(), directFriends.end());
    exclude.insert(name);

    set<string> fofSet;
    for (int i = 0; i < (int)directFriends.size(); i++) {
        const vector<string>& fof = adjList.at(directFriends[i]);
        for (int j = 0; j < (int)fof.size(); j++) {
            if (!exclude.count(fof[j])) {
                fofSet.insert(fof[j]);
            }
        }
    }
    result.assign(fofSet.begin(), fofSet.end());
    return result;
}

// Returns list of mutual friends between user a and user b
vector<string> SocialGraph::getMutualFriends(const string& a, const string& b) const {
    vector<string> mutual;
    if (!users.count(a) || !users.count(b)) {
        cerr << "[ERROR] One or both users not found.\n";
        return mutual;
    }

    const vector<string>& listA = adjList.at(a);
    const vector<string>& listB = adjList.at(b);
    set<string> setB(listB.begin(), listB.end());

    for (int i = 0; i < (int)listA.size(); i++) {
        if (setB.count(listA[i])) {
            mutual.push_back(listA[i]);
        }
    }
    return mutual;
}

int SocialGraph::getMutualFriendCount(const string& a, const string& b) const {
    return (int)getMutualFriends(a, b).size();
}

// Recommends friends ranked by mutual friend count
vector<pair<string,int>> SocialGraph::recommendFriends(const string& name) const {
    vector<pair<string,int>> recommendations;
    if (!users.count(name)) {
        cerr << "[ERROR] User not found: " << name << "\n";
        return recommendations;
    }

    vector<string> candidates = getFriendOfFriends(name);

    for (int i = 0; i < (int)candidates.size(); i++) {
        int mutualCount = getMutualFriendCount(name, candidates[i]);
        recommendations.push_back(make_pair(candidates[i], mutualCount));
    }

    // Sort by mutual friend count descending
    sort(recommendations.begin(), recommendations.end(),
         [](const pair<string,int>& x, const pair<string,int>& y) {
             return x.second > y.second;
         });

    return recommendations;
}

void SocialGraph::displayRecommendations(const string& name) const {
    cout << "\n===== Friend Recommendations for " << name << " =====\n";
    vector<pair<string,int>> recs = recommendFriends(name);

    if (recs.empty()) {
        cout << "  No recommendations found.\n";
    } else {
        for (int i = 0; i < (int)recs.size(); i++) {
            cout << "  " << (i+1) << ". " << recs[i].first
                 << "  [" << recs[i].second << " mutual friend(s)]\n";
        }
    }
    cout << "=============================================\n";
}

// ── Weighted Connections ──

bool SocialGraph::setFriendshipWeight(const string& a, const string& b, int weight) {
    if (!users.count(a) || !users.count(b)) {
        cerr << "[ERROR] One or both users not found.\n";
        return false;
    }
    // Check friendship exists
    const vector<string>& listA = adjList.at(a);
    if (find(listA.begin(), listA.end(), b) == listA.end()) {
        cerr << "[ERROR] No friendship between " << a << " and " << b << "\n";
        return false;
    }
    if (weight < 1 || weight > 10) {
        cerr << "[ERROR] Weight must be between 1 and 10.\n";
        return false;
    }
    adjWeights[a][b] = weight;
    adjWeights[b][a] = weight;
    cout << "[OK] Weight set: " << a << " <-> " << b
         << " = " << weight << " (" << getConnectionStrength(weight) << ")\n";
    return true;
}

int SocialGraph::getFriendshipWeight(const string& a, const string& b) const {
    map<string, map<string,int>>::const_iterator it = adjWeights.find(a);
    if (it == adjWeights.end()) return 0;
    map<string,int>::const_iterator it2 = it->second.find(b);
    if (it2 == it->second.end()) return 0;
    return it2->second;
}

string SocialGraph::getConnectionStrength(int weight) const {
    if (weight >= 8) return "Strong";
    if (weight >= 4) return "Medium";
    return "Weak";
}

void SocialGraph::displayWeightedConnections(const string& name) const {
    if (!users.count(name)) {
        cerr << "[ERROR] User not found: " << name << "\n";
        return;
    }
    cout << "\n===== Weighted Connections for " << name << " =====\n";
    const vector<string>& friends = adjList.at(name);
    if (friends.empty()) {
        cout << "  (no friends)\n";
    } else {
        for (int i = 0; i < (int)friends.size(); i++) {
            int w = getFriendshipWeight(name, friends[i]);
            cout << "  " << friends[i]
                 << "  [Weight: " << w << " | " << getConnectionStrength(w) << "]\n";
        }
    }
    cout << "==============================================\n";
}
