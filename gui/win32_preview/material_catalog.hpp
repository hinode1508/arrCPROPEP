#pragma once
#include <filesystem>
#include <fstream>
#include <istream>
#include <stdexcept>
#include <string>
#include <vector>

namespace material_catalog {
inline std::string trim(const std::string& s) {
    const auto begin=s.find_first_not_of(" \t\r\n");
    if(begin==std::string::npos) return {};
    return s.substr(begin,s.find_last_not_of(" \t\r\n")-begin+1);
}
inline std::vector<std::wstring> read_names(std::istream& in) {
    std::vector<std::string> names;
    std::string line;
    while(std::getline(in,line)) {
        if(!line.empty() && line.back()=='\r') line.pop_back();
        if(trim(line).empty() || line.front()=='*') continue;
        if(line.front()=='+') {
            if(names.empty() || line.size()<9)
                throw std::runtime_error("Invalid name continuation");
            const auto more=trim(line.substr(9,69));
            if(!more.empty()) names.back()+=" "+more;
            continue;
        }
        if(line.size()<39) throw std::runtime_error("Invalid fixed-width record");
        const auto name=trim(line.substr(9,30));
        if(name.empty()) throw std::runtime_error("Empty material name");
        names.push_back(name);
    }
    if(in.bad()) throw std::runtime_error("Database read error");
    if(names.empty()) throw std::runtime_error("No material names found");
    std::vector<std::wstring> result;
    result.reserve(names.size());
    // The existing fixed-width catalog is ASCII. Reject unsupported
    // bytes instead of silently corrupting a name.
    for(const auto& name:names) {
        std::wstring value;
        for(unsigned char c:name) {
            if(c>127) throw std::runtime_error("Non-ASCII material name");
            value.push_back(static_cast<wchar_t>(c));
        }
        result.push_back(std::move(value));
    }
    return result;
}
inline std::vector<std::wstring> read_file(const std::filesystem::path& path) {
    std::ifstream in(path,std::ios::binary);
    if(!in) throw std::runtime_error("Cannot open database");
    return read_names(in);
}
}
