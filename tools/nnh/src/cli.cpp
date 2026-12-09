#include "cli.hpp"

namespace nnh::tool {

bool parse_command_line(const std::vector<std::string>& args, Options& out, std::string& error) {
    out = Options{};
    error.clear();
    if (args.empty() || args[0] == "help" || args[0] == "--help" || args[0] == "-h") return true;
    const std::string& command = args[0];
    if (command == "--version") { // spec 033 FR-1
        out.command = Command::Version;
        if (args.size() > 1) {
            error = "--version takes nothing after it";
            return false;
        }
        return true;
    }
    if (command == "new") {
        out.command = Command::New;
        return cli_parts::parse_new(args, out, error);
    }
    if (command == "doctor") {
        out.command = Command::Doctor;
        return cli_parts::parse_doctor(args, out, error);
    }
    if (command == "build") {
        out.command = Command::Build;
    } else if (command == "run") {
        out.command = Command::Run;
    } else if (command == "install") {
        out.command = Command::Install;
    } else if (command == "restore-assets") { // spec 031: after a script that was interrupted mid-swap
        out.command = Command::RestoreAssets;
    } else if (command == "serve" || command == "unpair") {
        out.command = command == "serve" ? Command::Serve : Command::Unpair;
        for (std::size_t i = 1; i < args.size(); ++i) {
            if (command == "serve" && args[i] == "--release") {
                out.release = true;
            } else {
                error = "nnh " + command + " takes no '" + args[i] + "'" +
                        (command == "serve" ? " (the console picks the game; --release is the only option)" : "");
                return false;
            }
        }
        return true;
    } else {
        error = "unknown command '" + command + "' (nnh help lists them)";
        return false;
    }
    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "--release") {
            out.release = true;
        } else if (a == "--pc") {
            out.pc = true;
        } else if (a == "--console") {
            if (i + 1 >= args.size()) {
                error = "--console needs the console's IP address";
                return false;
            }
            out.console = args[++i];
        } else if (a == "--tunes" || a == "--hold") {
            if (out.command != Command::Run) {
                error = a + " is for nnh run";
                return false;
            }
            out.hold = true;
            if (a == "--tunes") {
                if (i + 1 >= args.size()) {
                    error = "--tunes needs a file (a dump)";
                    return false;
                }
                out.tunes = args[++i];
            }
        } else if (a == "--no-reload") {
            if (out.command != Command::Run) {
                error = a + " is for nnh run";
                return false;
            }
            out.no_reload = true;
        } else if (a == "--eye") { // spec 041 FR-16: NNH_SIM_EYE for the simulator
            if (out.command != Command::Run) {
                error = a + " is for nnh run --pc";
                return false;
            }
            if (i + 1 >= args.size()) {
                error = "--eye needs left, right or anaglyph";
                return false;
            }
            out.eye = args[++i];
            if (out.eye != "left" && out.eye != "right" && out.eye != "anaglyph") {
                error = "--eye is left, right or anaglyph (not '" + out.eye + "')";
                return false;
            }
        } else if (a == "--script" || a == "--no-build" || a == "--keep-open") {
            if (out.command != Command::Run) {
                error = a + " is for nnh run";
                return false;
            }
            if (a == "--no-build") {
                out.no_build = true;
            } else if (a == "--keep-open") {
                out.keep_open = true;
            } else if (i + 1 >= args.size()) {
                error = "--script needs a script file (.nnhs)";
                return false;
            } else {
                out.script = args[++i];
            }
        } else if (!a.empty() && a[0] == '-') {
            error = "unknown option '" + a + "'";
            return false;
        } else if (out.game.empty()) {
            out.game = a;
        } else {
            error = "one game at a time ('" + out.game + "' and '" + a + "')";
            return false;
        }
    }
    if (out.game.empty()) {
        error = "which game? e.g. nnh " + command + " hello";
        return false;
    }
    if (out.command == Command::Install && out.pc) {
        error = "install puts a .cia on the console: --pc doesn't apply";
        return false;
    }
    if (!out.eye.empty() && !out.pc) {
        error = "--eye picks what the simulator's window shows: it needs --pc (the console shows both eyes)";
        return false;
    }
    if (out.hold && out.release) {
        error = "Release builds have no live values: --tunes and --hold need a Development build (no --release)";
        return false;
    }
    if (!out.script.empty() && out.release) {
        error = "Release builds have no remote control: run scripts on a Development build (no --release)";
        return false;
    }
    return true;
}

bool closes_game_at_end(const Options& options) { return !options.script.empty() && !options.keep_open; }

const char* help_text() {
    return "nnh — the NNHGE tool (specs 010, 011, 013, 033)\n"
           "\n"
           "  nnh new <name> [--title <text>] [--author <text>] [--engine <path>] [--unique-id <hex>]\n"
           "                                        create the game project <name>/ in this folder (a scene, a\n"
           "                                        sprite, a sound, a test script, a .cia set up); --engine\n"
           "                                        <path>: the local engine (NNHGE_ENGINE_DIR); --unique-id:\n"
           "                                        the .cia's ID, 0x00300-0xF7FFF (default: a random one)\n"
           "  nnh doctor [--online] [--console <ip>] [--pc]\n"
           "                                        check the tools (and the project you are in): one line per\n"
           "                                        check, a fix under each problem; exit 0 ready, 1 not.\n"
           "                                        --online also tries the pinned downloads and finds the\n"
           "                                        console; --console <ip> checks that console; --pc: the 3DS\n"
           "                                        tools are reported but don't fail\n"
           "  nnh build <game> [--release] [--pc]   build a game for the 3DS (Development) or the PC\n"
           "  nnh run <game> [--release] [--console <ip>] [--pc] [--script <file.nnhs>] [--keep-open]\n"
           "                [--no-build] [--tunes <file>] [--hold] [--no-reload] [--eye left|right|anaglyph]\n"
           "                                        build, send to the Homebrew Launcher (press Y on the\n"
           "                                        console) and show the game's log; --pc runs the simulator.\n"
           "                                        While it runs, type script commands to drive the game\n"
           "                                        (type help to list them; end gives the controls back).\n"
           "                                        --script runs a test script (Debug/Development builds\n"
           "                                        only): exit 0 pass, 1 fail, 2 could not run. At its end\n"
           "                                        the game closes (the console goes back to the Homebrew\n"
           "                                        Launcher); --keep-open leaves it running. --no-build\n"
           "                                        runs what is already built. --tunes <file> starts the game\n"
           "                                        held and sends a dump's values before frame 1; --hold only\n"
           "                                        starts it held (live values, Debug/Development builds).\n"
           "                                        Saving a file in the game's assets folder reloads it in\n"
           "                                        the running game (hot reload, Debug/Development builds;\n"
           "                                        type reload to force one); --no-reload turns it off.\n"
           "                                        --eye (with --pc): the simulator's window shows the left\n"
           "                                        eye, the right eye or a red/cyan anaglyph of the top screen\n"
           "  nnh install <game> [--console <ip>]   build the .cia and install it with FBI (Remote Install ->\n"
           "                                        Receive URLs over the network)\n"
           "  nnh restore-assets <game>              put back the assets a test script swapped and couldn't\n"
           "                                        restore (it was interrupted; spec 031)\n"
           "  nnh serve [--release]                 wait for NNH Link on the console: it lists the games,\n"
           "                                        asks for builds and starts them (spec 011); Ctrl+C stops\n"
           "  nnh unpair                            forget every console paired with nnh serve\n"
           "  nnh --version                         this nnh's version, protocols, system and build kind\n"
           "  nnh help                              this text\n"
           "\n"
           "<game> is the target name given to nnh_add_game(). The console is found on the local network\n"
           "and remembered; --console sets it. Logs are saved in build/logs/<game>-<date>-<time>.txt and\n"
           "screenshots in the folder of the same name. NNH_PRESET=<preset> builds and runs from another\n"
           "preset of the same system (e.g. pc-debug). Scripts: docs/guides/testing-on-the-console.md.\n";
}

} // namespace nnh::tool
