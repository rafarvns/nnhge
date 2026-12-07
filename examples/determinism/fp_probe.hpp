#pragma once
// The float probe (spec 037 Q2): fixed operations at the edge of what a float can hold, logged as bit patterns
// (`probe: <name> XXXXXXXX`, one line per frame so a script can expect each). tests/probe.nnhs expects the
// simulator's lines; a line that differs on the console is a finding for the guide's "outside the promise" list, not
// a failure of the kit (its helpers never get near these values). Operands are volatile: nothing is folded by the
// compiler.

class FpProbe {
public:
    /// Runs every operation now and keeps the lines.
    void start();
    /// Once per frame: logs the next line; the last is `probe: done`.
    void update();
    bool running() const { return next_ < count_; }

private:
    static constexpr int kMaxLines = 16;
    void line(const char* name, float value);

    char lines_[kMaxLines][72] = {};
    int count_ = 0;
    int next_ = 0;
};
