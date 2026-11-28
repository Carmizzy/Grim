#include "datafile.h"
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace eng {

float DataLine::num(size_t i, float def) const {
    if (i >= tokens.size()) return def;
    char* end = nullptr;
    float v = std::strtof(tokens[i].c_str(), &end);
    return end == tokens[i].c_str() ? def : v;
}

std::string DataLine::str(size_t i, const std::string& def) const {
    return i < tokens.size() ? tokens[i] : def;
}

std::string DataLine::path(size_t i) const {
    std::string p = str(i);
    if (dir.empty() || p.empty()) return p;
    return (std::filesystem::path(dir) / p).lexically_normal().string();
}

DataFile DataFile::fromString(const std::string& text, const std::string& source) {
    DataFile f;
    std::istringstream in(text);
    std::string line;
    int n = 0;
    while (std::getline(in, line)) {
        ++n;
        size_t hash = line.find('#');
        if (hash != std::string::npos) line.erase(hash);
        std::istringstream ls(line);
        DataLine dl;
        dl.lineNumber = n;
        dl.source = source;
        std::string tok;
        while (ls >> tok) dl.tokens.push_back(tok);
        if (!dl.tokens.empty()) f.lines.push_back(std::move(dl));
    }
    return f;
}

namespace {
bool loadInto(DataFile& f, const std::string& path, int depth) {
    std::ifstream in(path);
    if (!in) return false;
    f.files.push_back(path);
    std::stringstream ss;
    ss << in.rdbuf();
    std::filesystem::path p(path);
    DataFile part = DataFile::fromString(ss.str(), p.filename().string());
    for (DataLine& l : part.lines) {
        l.dir = p.parent_path().string();
        if (l.key() == "include" && l.size() >= 2) {
            std::string inc = l.path(1);
            if (depth > 8 || !loadInto(f, inc, depth + 1)) {
                if (f.error.empty()) f.error = l.where() + ": cannot include " + inc;
            }
        } else {
            f.lines.push_back(std::move(l));
        }
    }
    return true;
}
} // namespace

bool DataFile::load(const std::string& path) {
    *this = DataFile();
    return loadInto(*this, path, 0);
}

FileWatcher::FileWatcher(std::string path) : path_(std::move(path)) {
    changed(); // record the starting time so the first real check reports false
}

bool FileWatcher::changed() {
    if (path_.empty()) return false;
    std::error_code ec;
    auto t = std::filesystem::last_write_time(path_, ec);
    if (ec) return false;
    if (!haveTime_) { last_ = t; haveTime_ = true; return false; }
    if (t != last_) { last_ = t; return true; }
    return false;
}

} // namespace eng
