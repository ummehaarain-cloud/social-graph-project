#pragma once
#include <map>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <iostream>
#include "user.h"
using namespace std;

class SocialGraph {
public:
    map<string, User>            users;
    map<string, vector<string>>  adjList;

    // Weighted edges: adjWeights[a][b] = friendship strength score
    map<string, map<string, int>> adjWeights;

    // ───── Member 1: User & Graph Management ─────
    bool loadUsersFromFile(const string& filename);
    void addUser(const User& u);
    bool addFriendship(const string& a, const string& b);
    bool removeFriendship(const string& a, const string& b);
    User* searchUser(const string& name);
    void displayUser(const string& name) const;
    void displayAllUsers() const;
    void displayGraph() const;
    int  getUserCount() const;
    int  getFriendCount(const string& name) const;

    // ───── Member 2: BFS & Friend Recommendation ─────
    vector<string> bfsTraversal(const string& startName) const;
    vector<string> getFriendOfFriends(const string& name) const;
    vector<string> getMutualFriends(const string& a, const string& b) const;
    int            getMutualFriendCount(const string& a, const string& b) const;
    vector<pair<string,int>> recommendFriends(const string& name) const;
    void           displayRecommendations(const string& name) const;

    // Weighted connections
    bool setFriendshipWeight(const string& a, const string& b, int weight);
    int  getFriendshipWeight(const string& a, const string& b) const;
    void displayWeightedConnections(const string& name) const;
    string getConnectionStrength(int weight) const;

    // ───── Exposed to Member 3 ─────
    const map<string, vector<string>>& getAdjList()    const { return adjList;  }
    const map<string, User>&           getUsers()      const { return users;    }
    const map<string, map<string,int>>& getWeights()   const { return adjWeights; }
};
