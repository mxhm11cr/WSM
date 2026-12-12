#include "wsm/portable_args.hpp"
#include <iostream>
#include <string>
#include <vector>

using namespace wsm::runtime;

#define CHECK(c) do { if (!(c)) { std::cerr << "line " << __LINE__ << ": " #c "\n"; return __LINE__; } } while (0)

int main() {
    {
        const std::string toml =
            "name = \"t\"\n"
            "extra_args = [\n"
            "    \"-vnc\",\n"
            "    \"127.0.0.1:15,display=gfx\",\n"
            "    \"-set\",\n"
            "    \"drive.disk.detect-zeroes=on\",\n"
            "    \"-set\",\n"
            "    \"drive.disk.l2-cache-size=32M\",\n"
            "    \"-qmp\",\n"
            "    \"unix:D:/WSM/runtime/reims-ctl/vms/wsm-default/wsm-in.sock,server=on,wait=off\",\n"
            "    \"-qmp\",\n"
            "    \"unix:D:/WSM/runtime/reims-ctl/vms/wsm-default/wsm-cap.sock,server=on,wait=off\",\n"
            "    \"-device\",\n"
            "    \"virtio-balloon-pci\",\n"
            "    \"-drive\",\n"
            "    \"file=D:/u/backup.qcow2,if=none,id=extra,format=qcow2\",\n"
            "]\n"
            "[display]\nresolution = \"1920x1080\"\n";
        std::vector<std::string> tokens;
        CHECK(read_extra_args(toml, tokens));
        CHECK(tokens.size() == 14);
        const auto kept = without_wsm_extras(tokens);
        CHECK(kept.size() == 4);
        CHECK(kept[0] == "-device" && kept[1] == "virtio-balloon-pci" && kept[2] == "-drive" &&
              kept[3] == "file=D:/u/backup.qcow2,if=none,id=extra,format=qcow2");
        CHECK(quote_extra_args(kept) ==
              "'-device' 'virtio-balloon-pci' '-drive' 'file=D:/u/backup.qcow2,if=none,id=extra,format=qcow2'");
        CHECK(quote_extra_args({}).empty());
    }
    {
        // Basic strings escape backslashes; a Windows QMP path still matches.
        const std::string toml =
            "extra_args = [\"-qmp\", \"unix:D:\\\\WSM\\\\vms\\\\wsm-cap.sock,server=on,wait=off\", \"-set\", \"drive.disk.cache.no-flush=on\"]\n";
        std::vector<std::string> tokens;
        CHECK(read_extra_args(toml, tokens));
        CHECK(tokens.size() == 4 && tokens[1] == "unix:D:\\WSM\\vms\\wsm-cap.sock,server=on,wait=off");
        CHECK(without_wsm_extras(tokens).empty());
    }
    {
        // Literal (single-quoted) strings, comments in the array, and a byte-order mark.
        const std::string toml =
            "\xEF\xBB\xBFname = \"t\"\r\nextra_args = [\r\n"
            "  # WSM's own, then the user's\r\n"
            "  '-vnc', '127.0.0.1:15,display=gfx',  # frames\r\n"
            "  '-set', 'x=a', '-device', \"virtio-balloon-pci\",\r\n]\r\n";
        std::vector<std::string> tokens;
        CHECK(read_extra_args(toml, tokens));
        const auto kept = without_wsm_extras(tokens);
        CHECK(kept.size() == 4 && kept[1] == "x=a");
    }
    {
        // A drive whose id only starts with WSM's is the user's.
        const std::string toml =
            "extra_args = ['-drive', 'file=D:/u/w.qcow2,if=none,id=wsmwork2,format=qcow2', "
            "'-device', 'virtio-blk-pci,drive=wsmwork2']\n";
        std::vector<std::string> tokens;
        CHECK(read_extra_args(toml, tokens));
        CHECK(without_wsm_extras(tokens).size() == 4);
    }
    {
        // The work disk is stripped; a QMP socket that only starts with its name is not.
        const std::string toml =
            "extra_args = ['-drive', 'file=D:/u/w.qcow2,if=none,id=wsmwork,format=qcow2', "
            "'-device', 'virtio-blk-pci,drive=wsmwork', "
            "'-qmp', 'unix:D:/u/wsm-in.sock2,server=on,wait=off', "
            "'-qmp', 'unix:D:/u/wsm-cap.sock,server=on,wait=on', "
            "'-qmp', 'unix:D:/u/mywsm-in.sock,server=on,wait=off', "
            "'-qmp', 'unix:D:/u/wsm-in.sock,server=on,wait=off,foo=bar']\n";
        std::vector<std::string> tokens;
        CHECK(read_extra_args(toml, tokens));
        const auto kept = without_wsm_extras(tokens);
        CHECK(kept.size() == 8 && kept[1] == "unix:D:/u/wsm-in.sock2,server=on,wait=off" &&
              kept[3] == "unix:D:/u/wsm-cap.sock,server=on,wait=on" &&
              kept[5] == "unix:D:/u/mywsm-in.sock,server=on,wait=off" &&
              kept[7] == "unix:D:/u/wsm-in.sock,server=on,wait=off,foo=bar");
    }
    {
        // An indented top-level key is still the file's extra_args.
        const std::string toml = "  extra_args = ['-vnc', '127.0.0.1:15,display=gfx', '--append']\n";
        std::vector<std::string> tokens;
        CHECK(read_extra_args(toml, tokens));
        const auto kept = without_wsm_extras(tokens);
        CHECK(kept.size() == 1 && kept[0] == "--append");
    }
    {
        // '#' inside a string is part of it, not a comment.
        std::vector<std::string> tokens;
        CHECK(read_extra_args("extra_args = [\"a#b\"]\n", tokens) && tokens.size() == 1 && tokens[0] == "a#b");
    }
    {
        // Multi-line strings: a newline right after the opening quote is trimmed, quotes may
        // stand inside, a backslash at a line's end joins it to the next line, and a literal
        // string takes no escapes.
        const std::string toml =
            "extra_args = [\n"
            "  \"\"\"\n-vnc\"\"\",\n"
            "  \"\"\"127.0.0.1:15,display=gfx\"\"\",\n"
            "  \"\"\"-device\"\"\",\n"
            "  \"\"\"virtio-\\\n      balloon-pci\"\"\",\n"
            "  '''say \"\"hi\"\"''',\n"
            "  '''-qmp''', '''a''b''',\n"
            "]\n";
        std::vector<std::string> tokens;
        CHECK(read_extra_args(toml, tokens));
        CHECK(tokens.size() == 7);
        CHECK(tokens[0] == "-vnc" && tokens[1] == "127.0.0.1:15,display=gfx");
        CHECK(tokens[3] == "virtio-balloon-pci");
        CHECK(tokens[4] == "say \"\"hi\"\"" && tokens[6] == "a''b");
        const auto kept = without_wsm_extras(tokens);
        CHECK(kept.size() == 5 && kept[0] == "-device" && kept[2] == "say \"\"hi\"\"");
    }
    {
        // An escape works in a multi-line basic string, and up to two quotes may stand
        // before the closing quotes.
        std::vector<std::string> tokens;
        CHECK(read_extra_args("extra_args = [\"\"\"a\\tb\"\"\"]\n", tokens) && tokens.size() == 1 &&
              tokens[0] == "a\tb");
        CHECK(read_extra_args("extra_args = [\"\"\"a\"\"\"\"]\n", tokens) && tokens.size() == 1 &&
              tokens[0] == "a\"");
    }
    {
        // A CRLF right after the opening quote is trimmed; a run of five quotes closes with
        // two quotes of content; a literal keeps its backslash and may hold quotes before
        // the close; a \u escape works; whitespace may stand before a line-ending backslash's
        // newline.
        std::vector<std::string> tokens;
        CHECK(read_extra_args("extra_args = [\"\"\"\r\na\"\"\"]\n", tokens) && tokens.size() == 1 &&
              tokens[0] == "a");
        CHECK(read_extra_args("extra_args = [\"\"\"a\"\"\"\"\"]\n", tokens) && tokens.size() == 1 &&
              tokens[0] == "a\"\"");
        CHECK(read_extra_args("extra_args = ['''a\\b''']\n", tokens) && tokens.size() == 1 &&
              tokens[0] == "a\\b");
        CHECK(read_extra_args("extra_args = ['''a''''']\n", tokens) && tokens.size() == 1 &&
              tokens[0] == "a''");
        CHECK(read_extra_args("extra_args = [\"\"\"\\u0041\"\"\"]\n", tokens) && tokens.size() == 1 &&
              tokens[0] == "A");
        CHECK(read_extra_args("extra_args = [\"\"\"a\\  \r\n   b\"\"\"]\n", tokens) && tokens.size() == 1 &&
              tokens[0] == "ab");
    }
    {
        // A saved env value: reims-ctl's basic quotes or a hand-written literal one, with or
        // without spaces; a comment, a longer key or a value quoting the text is not one.
        CHECK(has_saved_env("a = 1\nREIMS_VGPU_WINDOW = \"0\"\n", "REIMS_VGPU_WINDOW"));
        CHECK(has_saved_env("\xEF\xBB\xBFREIMS_VGPU_WINDOW = \"0\"\n", "REIMS_VGPU_WINDOW"));
        CHECK(has_saved_env("REIMS_VGPU_WINDOW = '0'\n", "REIMS_VGPU_WINDOW"));
        CHECK(has_saved_env("  REIMS_VGPU_HEADLESS_MODE=\"1920x1080\"\n", "REIMS_VGPU_HEADLESS_MODE"));
        CHECK(!has_saved_env("REIMS_VGPU_WINDOW2 = \"0\"\n", "REIMS_VGPU_WINDOW"));
        CHECK(!has_saved_env("# REIMS_VGPU_WINDOW = \"0\"\n", "REIMS_VGPU_WINDOW"));
        CHECK(!has_saved_env("x = \"REIMS_VGPU_WINDOW = '0'\"\n", "REIMS_VGPU_WINDOW"));
        CHECK(!has_saved_env("REIMS_VGPU_WINDOW = 0\n", "REIMS_VGPU_WINDOW"));
    }
    {
        const std::string toml = "extra_args = [\"-vnc\", \"127.0.0.1:15,display=gfx\"]\n";
        std::vector<std::string> tokens;
        CHECK(read_extra_args(toml, tokens) && without_wsm_extras(tokens).empty());
    }
    {
        std::vector<std::string> tokens;
        CHECK(read_extra_args("extra_args = []\n", tokens) && tokens.empty());
        CHECK(read_extra_args("extra_args = ['a',]\n", tokens) && tokens.size() == 1);
        CHECK(read_extra_args("\xEF\xBB\xBF" "extra_args = [\"a\"]\n", tokens) && tokens.size() == 1);
    }
    {
        std::vector<std::string> tokens;
        CHECK(!read_extra_args("name = \"t\"\n", tokens));
        CHECK(!read_extra_args("extra_args = [\"\\q\"]\n", tokens));
        CHECK(!read_extra_args("extra_args = [1]\n", tokens));
        CHECK(!read_extra_args("extra_args = [\"a\"\n", tokens));   // unterminated array
        CHECK(!read_extra_args("extra_args = [\"a\n", tokens));     // unterminated string
        CHECK(!read_extra_args("extra_args = [\"\"\"a\\q\"\"\"]\n", tokens));   // unknown escape
        CHECK(!read_extra_args("extra_args = [\"a\" \"b\"]\n", tokens));   // missing comma
        CHECK(!read_extra_args("extra_args = [,\"a\"]\n", tokens));       // leading comma
        CHECK(!read_extra_args("extra_args = [\"a\",,\"b\"]\n", tokens)); // doubled comma
        CHECK(!read_extra_args("[extra_args]\nx = 1\n", tokens));   // a table, not the key
    }
    {
        // An absent key is not an unreadable one; a key under a table is not vm.toml's.
        std::vector<std::string> tokens;
        bool present = true;
        CHECK(!read_extra_args("name = \"t\"\n", tokens, &present) && !present);
        present = false;
        CHECK(!read_extra_args("extra_args = [1]\n", tokens, &present) && present);
        present = false;
        CHECK(!read_extra_args("extra_args = [\"\"\"a\n]\n", tokens, &present) && present);   // unterminated
        present = false;
        CHECK(!read_extra_args("extra_args = ['''a\n]\n", tokens, &present) && present);     // unterminated literal
        present = false;
        CHECK(!read_extra_args("extra_args = [\"\"\"a\"\"\"\"\"\"]\n", tokens, &present) && present);   // six quotes
        present = false;
        CHECK(!read_extra_args(
                  "extra_args = \"x\"\nother = ['-vnc', '127.0.0.1:15,display=gfx']\n", tokens, &present) &&
              present);   // not an array: another key's array is not read as it
        present = true;
        CHECK(!read_extra_args("[t]\nextra_args = ['a']\n", tokens, &present) && !present);
    }
    {
        // A device that uses WSM's drive is stripped with it, whatever options it carries.
        const std::string toml =
            "extra_args = ['-drive', 'file=D:/u/w.qcow2,if=none,id=wsmwork,format=qcow2', "
            "'-device', 'virtio-blk-pci,drive=wsmwork,serial=x', "
            "'-device', 'virtio-blk-pci,drive=wsmwork2']\n";
        std::vector<std::string> tokens;
        CHECK(read_extra_args(toml, tokens));
        const auto kept = without_wsm_extras(tokens);
        CHECK(kept.size() == 2 && kept[1] == "virtio-blk-pci,drive=wsmwork2");
    }
    {
        // Quoting: an embedded quote works as a shell token, and the whole is escaped for the
        // double quotes a caller puts around it.
        CHECK(quote_extra_args({"a'b"}) == "'a'\\''b'");
        CHECK(quote_extra_args({"a\"b"}) == "'a\\\"b'");
        CHECK(quote_extra_args({"a\\\"b"}) == "'a\\\\\\\"b'");
        CHECK(quote_extra_args({"a\\"}) == "'a\\'");
    }
    std::cout << "ok\n";
    return 0;
}
