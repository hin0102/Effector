#include "../log/log.hpp"
#include <cstdio>

int main ()
{
    Log::Init (0);                     

    int nOK = 0;
    for (int i = 0; i < 300; i++)
    {
        if (Log::Push (LogKind::Debug, i))
        {
            nOK++;
        }
    }

    printf ("true の回数 = %d\n", nOK);
    printf ("捨てた数   = %u\n", (unsigned) Log::DroppedCount ());
    printf ("期待値: 255 と 45\n");
    return 0;
}