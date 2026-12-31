/* SPDX-License-Identifier: GPL-2.0-or-later */
/* What canon_memory.h declares. The tests read many millions of words, so this file is compiled for speed (CMakeLists.txt). */
#include "support/canon_memory.h"

uint32_t &CanonMemory::operator[](uint32_t address) { return words_[address]; }

uint32_t CanonMemory::read(uint32_t address)
{
    check(address);
    if (before_read)
        before_read(address);
    const auto word = words_.find(address);
    return word == words_.end() ? 0u : word->second;
}

void CanonMemory::write(uint32_t address, uint32_t value)
{
    check(address);
    if (before_write)
        before_write(address, value);
    written.emplace_back(address, value);
    words_[address] = value;
}

void CanonMemory::check(uint32_t address) const
{
    if ((address & 3u) || address < 0x1000u || (address >= 0x80000000u && address < 0xC0000000u))
        ADD_FAILURE() << "no word of the camera has the address 0x" << std::hex << address;
    if (address - closed_.first < closed_.second) /* also a part that goes over the highest address */
        ADD_FAILURE() << "0x" << std::hex << address << " lies in a record that must not be read";
}

CanonMemory &canon_memory()
{
    static CanonMemory memory;
    return memory;
}
