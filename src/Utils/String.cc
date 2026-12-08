/*
 *  Hector: a beamline propagation tool
 *  Copyright (C) 2016-2026  Laurent Forthomme
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <algorithm>
#include <cstdarg>  // For va_start, etc.
#include <fstream>
#include <locale>
#include <sstream>

#include "Hector/Utils/String.h"

namespace hector {
  std::string format(const std::string fmt, ...) {
    int size = (static_cast<int>(fmt.size())) * 2 + 50;
    std::string str;
    va_list ap;
    while (true) {
      str.resize(size);
      va_start(ap, fmt);
      int n = vsnprintf((char*)str.data(), size, fmt.c_str(), ap);
      va_end(ap);
      if (n > -1 && n < size) {
        str.resize(n);
        return str;
      }
      if (n > -1)
        size = n + 1;
      else
        size *= 2;  // retry with a larger size
    }
    return str;
  }

  std::vector<std::string> tokenise(const std::string& line) {
    std::vector<std::string> out;
    std::string tok;
    bool in_quotes = false, has_tok = false;
    for (const char c : line) {
      if (c == '"') {
        in_quotes = !in_quotes;
        tok += c;
        has_tok = true;
      } else if (!in_quotes && std::isspace(static_cast<unsigned char>(c))) {
        if (has_tok)
          out.emplace_back(tok);
        tok.clear();
        has_tok = false;
      } else {
        tok += c;
        has_tok = true;
      }
    }
    if (has_tok)
      out.emplace_back(tok);
    return out;
  }

  std::string trim(const std::string& str) {
    size_t first = str.find_first_not_of(' ');
    if (first == std::string::npos)  // empty or blank string
      return "";
    std::string tmp = str.substr(first, str.find_last_not_of(' ') - first + 1);
    first = tmp.find_first_not_of('"');
    if (first == std::string::npos)  // only quotes
      return "";
    return tmp.substr(first, tmp.find_last_not_of('"') - first + 1);
  }

  std::string lowercase(const std::string& str) {
    std::string s(str);
    std::transform(str.begin(), str.end(), s.begin(), ::tolower);
    return s;
  }

  std::string colourise(const std::string& str, Colour col, Modifier mod) {
    if (mod == Modifier::reset)
      return format("\033[%dm%s\033[0m", (int)col, str.c_str());
    if (col == Colour::reset)
      return format("\033[%dm%s\033[0m", (int)mod, str.c_str());
    return format("\033[%d;%dm%s\033[0m", (int)col, (int)mod, str.c_str());
  }

  std::string now(const std::string& fmt) {
    auto now = std::time(nullptr);
    std::tm tm;
    localtime_r(&now, &tm);
    char out_str[50];
    strftime(out_str, 50, fmt.c_str(), &tm);
    return std::string(out_str);
  }

  std::string replaced(std::string text, const std::string& from, const std::string& to) {
    const auto pos = text.find(from);
    if (pos != std::string::npos)
      text.replace(pos, from.size(), to);
    return text;
  }

  std::string readFile(const std::string& path) {
    std::ifstream in(path);
    std::ostringstream os;
    os << in.rdbuf();
    return os.str();
  }
}  // namespace hector
