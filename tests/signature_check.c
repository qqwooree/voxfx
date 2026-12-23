/* Reads records (public key 32, signature 64, length u32 LE, message) from stdin, prints 1 for a valid one, else 0. */
#include "../aeth/third_party/monocypher/monocypher-ed25519.h"
#include <stdio.h>
#ifdef _WIN32
 #include <fcntl.h>
 #include <io.h>
#endif

int main (void)
{
    static uint8_t head[100], msg[1 << 16];
#ifdef _WIN32
    _setmode (_fileno (stdin), _O_BINARY);
#endif
    while (fread (head, 1, sizeof (head), stdin) == sizeof (head))
    {
        size_t n = (size_t) head[96] | ((size_t) head[97] << 8) | ((size_t) head[98] << 16) | ((size_t) head[99] << 24);
        if (n > sizeof (msg) || fread (msg, 1, n, stdin) != n) return 1;
        putchar (crypto_ed25519_check (head + 32, head, msg, n) == 0 ? '1' : '0');
    }
    return 0;
}
