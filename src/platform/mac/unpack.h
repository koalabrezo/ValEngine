// What the extractor compressed. Each system uses the compressor it has: the Mac its own LZFSE, Windows its XPRESS with Huffman.
#pragma once
#include <cstddef>
bool unpackMac(const unsigned char* from, size_t size, unsigned char* to, size_t whole);
bool unpackWindows(const unsigned char* from, size_t size, unsigned char* to, size_t whole);  // with the header of its Compression API
bool unpackXpress(const unsigned char* from, size_t size, unsigned char* to, size_t whole);  // one block, [MS-XCA] 2.2
