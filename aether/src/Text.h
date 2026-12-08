#pragma once

#include <QString>

namespace aether {

inline QString zh(const char* utf8)
{
    return QString::fromUtf8(utf8);
}

}
