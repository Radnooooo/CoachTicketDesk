#pragma once
#include <string>

namespace coach::console {
// Same credential format as QPasswordDigestor. The caller provides a random 16-byte salt.
std::string passwordKey(const std::string& password,const std::string& salt);
std::string toHex(const std::string& bytes);
std::string fromHex(const std::string& hex);
}
