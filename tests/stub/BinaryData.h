#pragma once
// Substitui o BinaryData gerado pelo JUCE: le Data/d70_syx_decoded.json de D70_DATA_PATH (definido na linha de comando).
#include <fstream>
#include <sstream>
#include <string>
namespace BinaryData
{
inline std::string& blob()
{
    static std::string b = [] { std::ifstream in (D70_DATA_PATH, std::ios::binary); std::stringstream ss; ss << in.rdbuf(); return ss.str(); }();
    return b;
}
inline const char* d70_syx_decoded_json = blob().c_str();
inline const int d70_syx_decoded_jsonSize = (int) blob().size();
}
