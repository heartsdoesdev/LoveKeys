#pragma once
// Just enough of Geode's Mod to run Store.cpp on its own. "Disk" is a JSON file.
#include <matjson.hpp>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

namespace geode {
struct SaveResult {
    bool isErr() const { return false; }
    std::string unwrapErr() const { return ""; }
};

class Mod {
public:
    static Mod* get() {
        static Mod mod;
        return &mod;
    }
    template <class T>
    T getSavedValue(std::string const& key) {
        if (!m_data.contains(key)) return T();
        return m_data[key];
    }
    template <class T>
    void setSavedValue(std::string const& key, T const& value) { m_data[key] = value; }
    SaveResult saveData() {
        std::ofstream(path()) << m_data.dump();
        return {};
    }

private:
    static char const* path() {
        auto p = std::getenv("LK_SAVE");
        return p ? p : "lk-save.json";
    }
    Mod() {
        std::ifstream in(path());
        std::stringstream text;
        text << in.rdbuf();
        m_data = matjson::parse(text.str()).unwrapOr(matjson::Value::object());
    }
    matjson::Value m_data;
};

namespace log {
    template <class... A>
    void warn(char const*, A&&...) {}
}
namespace prelude {
    using ::geode::Mod;
    namespace log = ::geode::log;
}
}
