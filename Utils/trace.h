//
// Created by Lawrence O'Connor on 11/28/26.
//

#ifndef TRACE_H
#define TRACE_H

#include <string>
#include <vector>
#include <mutex>

using namespace std;

class TraceLog {

private:
    vector<string> events;
    mutex logMutex;
public:
    void log(const string& event);
    void print();
};

#endif