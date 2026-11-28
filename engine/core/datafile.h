// Plain-text data files. One record per line: a keyword followed by values,
// separated by spaces. Everything after '#' is a comment.
//
//     box  0 -0.5 0   30 1 30   96 168 96    # centre, size, colour
//
// Levels, characters and tuning are all stored this way so they can be edited
// in any text editor while the game is running.
//
//     include grim/bones.txt
//
// pastes another file's lines in at that point (the path is relative to the
// file doing the including).
#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace eng {

struct DataLine {
    std::vector<std::string> tokens;
    int lineNumber = 0;
    std::string source;   // file name, for error messages
    std::string dir;      // folder of the file the line came from (empty if not from a file)
    // Resolves a path written on this line relative to the line's own file.
    std::string path(size_t i) const;
    std::string where() const { return (source.empty() ? "" : source + " ") + "line " + std::to_string(lineNumber); }
    const std::string& key() const { return tokens[0]; }
    size_t size() const { return tokens.size(); }
    // Number at token index i, or def if the token is missing.
    float num(size_t i, float def = 0.0f) const;
    std::string str(size_t i, const std::string& def = "") const;
};

struct DataFile {
    std::vector<DataLine> lines;
    std::vector<std::string> files;   // every file read, including included ones
    std::string error;                // set when an included file is missing
    bool load(const std::string& path);
    static DataFile fromString(const std::string& text, const std::string& source = "");
};

// Reports when a file on disk has been modified since the last check.
class FileWatcher {
public:
    explicit FileWatcher(std::string path = "");
    bool changed();
    const std::string& path() const { return path_; }
private:
    std::string path_;
    std::filesystem::file_time_type last_{};
    bool haveTime_ = false;
};

} // namespace eng
