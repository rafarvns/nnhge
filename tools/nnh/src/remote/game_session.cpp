// The session loop (see game_session.hpp). One thread: it polls the socket in short waits, so typed lines,
// the Hello timeout and the linger after a verdict are handled between reads.

#include "remote/game_session.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <vector>

#include "log_view.hpp"
#include "remote/game_stream.hpp"
#include "remote/png_writer.hpp"
#include "remote/script_runner.hpp"
#include "remote/stdin_lines.hpp"

namespace nnh::tool {
namespace {

using Clock = std::chrono::steady_clock;

/// How long one wait for the game's bytes lasts: typed lines and timeouts are looked at in between.
constexpr int kPollMs = 20;
/// The longest wait after a verdict for a game built before FB-017 to reach its Bye with quit.
constexpr long long kMaxQuitWaitMs = 60000;

long long ms_since(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
}

class Session {
public:
    Session(net::Socket& game, const SessionConfig& config) : game_(game), c_(config) {}

    int run() {
        if (c_.runner != nullptr) {
            c_.runner->start();
            flush();
        }
        while (!closed_ && !script_done()) {
            take_typed();
            if (c_.runner != nullptr) c_.runner->poll_reload(); // spec 031: watching, typed reloads
            check_hello();
            flush();
            if (!script_done()) receive(kPollMs);
        }
        const Clock::time_point verdict = Clock::now();
        const long long linger = linger_ms();
        while (!closed_ && ms_since(verdict) < linger) receive(kPollMs);
        return c_.runner != nullptr ? c_.runner->exit_code() : 0;
    }

private:
    net::Socket& game_;
    const SessionConfig& c_;
    remote::GameStream stream_;
    bool closed_ = false;
    bool hello_waiting_ = false;
    bool hello_reported_ = false;
    Clock::time_point hello_since_;

    /// The configured linger, or longer when the Bye with quit is stamped ahead (FB-017): a game built before the fix
    /// quits only once the input already sent has played (at 60 Hz, plus 1 s), and leaving earlier would drop it.
    long long linger_ms() const {
        const std::uint32_t frames = c_.runner != nullptr ? c_.runner->frames_until_quit() : 0;
        if (frames == 0) return c_.linger_ms;
        const long long wait = std::min(kMaxQuitWaitMs, static_cast<long long>(frames) * 1000 / 60 + 1000);
        return std::max(static_cast<long long>(c_.linger_ms), wait);
    }

    bool script_done() const {
        return c_.runner != nullptr && !c_.runner->interactive() && c_.runner->finished();
    }

    void write(const std::string& terminal, const std::string& saved) {
        std::fprintf(c_.out, "%s\n", terminal.c_str());
        std::fflush(c_.out);
        if (c_.log != nullptr) {
            std::fprintf(c_.log, "%s\n", saved.c_str());
            std::fflush(c_.log);
        }
    }

    void note(const std::string& text) { write("nnh: " + text, "nnh: " + text); }

    void take_typed() {
        if (c_.typed == nullptr || c_.runner == nullptr) return;
        std::string line;
        while (c_.typed->take(line)) c_.runner->on_typed(line);
    }

    /// The game has hello_timeout_ms to answer each Hello, counted from the last bytes it sent; no answer is
    /// reported once.
    void check_hello() {
        if (c_.runner == nullptr || !c_.runner->hello_sent() || c_.runner->attached()) {
            hello_waiting_ = false;
            hello_reported_ = false;
            return;
        }
        if (!hello_waiting_) {
            hello_waiting_ = true;
            hello_since_ = Clock::now();
        } else if (!hello_reported_ && ms_since(hello_since_) >= c_.hello_timeout_ms) {
            hello_reported_ = true;
            c_.runner->no_answer();
        }
    }

    void receive(int wait_ms) {
        if (!net::readable(game_, wait_ms)) return;
        std::uint8_t buffer[64 * 1024];
        const long n = game_.recv_some(buffer, sizeof buffer);
        std::vector<remote::StreamItem> items;
        if (n <= 0) {
            closed_ = true;
            stream_.finish(items);
            deliver(items);
            if (c_.runner != nullptr) c_.runner->on_closed();
            flush();
            return;
        }
        // Anything from the game while it owes a Hello answer shows it's alive (a slow init logging): wait again.
        if (hello_waiting_) hello_since_ = Clock::now();
        stream_.feed(buffer, static_cast<std::size_t>(n), items);
        deliver(items);
    }

    void deliver(std::vector<remote::StreamItem>& items) {
        for (remote::StreamItem& item : items) {
            if (item.is_record) {
                if (c_.runner != nullptr) c_.runner->on_record(std::move(item.record));
            } else {
                write(render_log_line(item.line, c_.colour), item.line);
                if (c_.runner != nullptr) c_.runner->on_line(item.line);
            }
            flush();
        }
    }

    /// What the runner handed out: messages go to the game (one write), screenshots to files, notes out.
    void flush() {
        if (c_.runner == nullptr) return;
        std::vector<std::uint8_t> bytes;
        for (const remote::MessageBytes& m : c_.runner->take_messages()) bytes.insert(bytes.end(), m.begin(), m.end());
        const std::vector<std::uint8_t> batch = c_.runner->take_bytes(); // spec 031: a reload batch, paced
        bytes.insert(bytes.end(), batch.begin(), batch.end());
        if (!bytes.empty() && !closed_) game_.send_all(bytes.data(), bytes.size()); // a failure shows as a close
        for (const remote::ScreenJob& job : c_.runner->take_screens()) save(job);
        for (const std::string& dump : c_.runner->take_dumps()) save_dump(dump);
        for (const std::string& text : c_.runner->take_notes()) note(text);
    }

    /// A dump (spec 030 FR-14) next to the log: <log name>-tunes.toml, then -tunes-2.toml, ...
    void save_dump(const std::string& text) {
        const std::string base = c_.shots_dir.empty() ? std::string("build/logs/live") : c_.shots_dir;
        ++dumps_;
        const std::string path = base + (dumps_ == 1 ? "-tunes.toml" : "-tunes-" + std::to_string(dumps_) + ".toml");
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
        std::FILE* f = std::fopen(path.c_str(), "wb");
        const bool ok = f != nullptr && std::fwrite(text.data(), 1, text.size(), f) == text.size();
        if (f != nullptr && std::fclose(f) != 0) f = nullptr;
        note(ok && f != nullptr ? "dump saved: " + path : "dump: can't write " + path);
    }
    int dumps_ = 0;

    void save(const remote::ScreenJob& job) {
        std::error_code ec;
        std::filesystem::create_directories(c_.shots_dir, ec);
        const std::string path = c_.shots_dir + "/" + job.file_name;
        const std::vector<std::uint8_t> png = remote::encode_png(job.image);
        std::FILE* f = std::fopen(path.c_str(), "wb");
        const bool ok = f != nullptr && std::fwrite(png.data(), 1, png.size(), f) == png.size();
        if (f != nullptr && std::fclose(f) != 0) f = nullptr;
        const std::string what = "line " + std::to_string(job.line) + " screenshot " + job.name;
        note(ok && f != nullptr ? what + " -> " + path : what + ": can't write " + path);
    }
};

} // namespace

int run_game_session(net::Socket& game, const SessionConfig& config) { return Session(game, config).run(); }

} // namespace nnh::tool
