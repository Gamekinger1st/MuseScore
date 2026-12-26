// SPDX-License-Identifier: GPL-3.0-only
#include "Bridge.h"
#include <iostream>
int main()
{
    if (!quill::engineCheck()) return 1;
    std::cout << "MuseScore pitch, duration and MSCZ self-test passed\n";
}
