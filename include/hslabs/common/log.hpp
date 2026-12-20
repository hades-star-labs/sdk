// The program's log. Every line goes to standard output with its time in UTC, and, once a folder is set, to the log
// file there (SetFileName); a line holding "PROBLEM:" also goes to problems.log. Problems are trouble talking to the
// server or the client library; the program's own errors carry "LOCAL:" instead (outcomes.hpp).
#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace hslabs::log {

void Line(const std::string &text, bool fromClient = false);

/// The folder for the log files, or none.
void SetFolder(std::optional<std::string> folder);
std::optional<std::string> Folder();
/// The log file's name in the folder: client.log unless a program names its own.
void SetFileName(std::string name);

/// How many lines the program has logged, and those numbered from `since` on that are still kept, with the number of
/// the last, for a program's API. The client library's own lines are not counted.
int Count();
std::pair<int, std::vector<std::string>> Since(int since);

/// While one is open on a thread, that thread's lines are dropped: a forecast run on a copy of the star would otherwise
/// log what the copy does as if the program had done it.
class Quiet {
public:
    Quiet();
    ~Quiet();
    Quiet(const Quiet &) = delete;
    Quiet &operator=(const Quiet &) = delete;
};

/// While one is open on a thread, that thread's lines go to `into` instead, for the caller to log or drop once it knows
/// which of several tries it keeps. A Quiet inside it still drops them.
class Hold {
public:
    /// Holds this thread's lines in `into` until destroyed.
    explicit Hold(std::vector<std::string> &into);
    ~Hold();
    Hold(const Hold &) = delete;
    Hold &operator=(const Hold &) = delete;

private:
    std::vector<std::string> *outer_;
};

/// Receives each of the program's own lines (not the client library's), stamped, besides the sink, on the thread that
/// logged it, so it must not block: a status panel or a control link, say.
using Listener = void (*)(const std::string &line);
/// How many listeners the log takes, for the process.
inline constexpr int MaxListeners = 4;
/// Adds a listener; throws std::logic_error past MaxListeners.
void AddListener(Listener listener);
/// Receives each line, stamped, with whether it came from the client library, in place of standard output.
using Sink = void (*)(const char *line, bool fromClient);
/// Where each line goes in place of standard output; null for standard output.
void SetSink(Sink sink);

/// The time now as the log writes it: 2026-12-14 09:30:00Z.
std::string Now();

}  // namespace hslabs::log
