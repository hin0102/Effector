#include "../log/log.hpp"
#include <cstdio>

static void WriteToScreen (const char *text, int length)
{
    fwrite (text, 1, (size_t) length, stdout);
}


static int s_nLines = 0;
static void CountLines (const char *text, int length)
{
    (void) text;
    (void) length;
    s_nLines++;
}

int main ()
{

    printf ("--- 確認1: 4 件入れて全部出す ---\n");
    Log::Init (WriteToScreen);
    Log::Push (LogKind::BootDone);
    Log::Push (LogKind::EffectOnOff, 1, 1);
    Log::Push (LogKind::ProcTime, 812, 2050, 0);
    Log::Push (LogKind::Debug, -5, 0, 2147483647);
    Log::Flush (10);                   

    printf ("--- 確認2: 3 件入れて 1 件ずつ出す ---\n");
    Log::Push (LogKind::Volume, 1);
    Log::Push (LogKind::Volume, 2);
    Log::Push (LogKind::Volume, 3);
    printf ("[1回目]\n");
    Log::Flush (1);
    printf ("[2回目]\n");
    Log::Flush (1);
    printf ("[3回目]\n");
    Log::Flush (1);
    printf ("[4回目: 空なので何も出ない]\n");
    Log::Flush (1);

    
    printf ("--- 確認3: 300 件入れて全部出す ---\n");
    Log::Init (CountLines);
    int nOK = 0;
    for (int i = 0; i < 300; i++)
    {
        if (Log::Push (LogKind::Debug, i))
        {
            nOK++;
        }
    }
    Log::Flush (1000);
    printf ("入った数 = %d, 出た行数 = %d (期待値 255, 255)\n", nOK, s_nLines);

    bool bAgain = Log::Push (LogKind::Debug, 999);
    printf ("空になった後の Push = %s (期待値 true)\n", bAgain ? "true" : "false");

    return 0;
}