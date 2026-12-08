// log.cpp - M-04 ログ
//
// リングバッファに記録を預かり、Flush() で少しずつ PC へ送る。
#include "log.hpp"

#ifdef __circle__
    #include <circle/timer.h>
    #include <circle/synchronize.h>
#else
    #include <chrono>
#endif

// 箱の数。2 の累乗にすること(& で 0 に戻すため)
// TODO: config 担当と相談して config.hpp へ移す
static const unsigned LOG_QUEUE_SIZE = 256;
static const unsigned LOG_QUEUE_MASK = LOG_QUEUE_SIZE - 1;
static const int LOG_LINE_SIZE = 96;

// ---- log.cpp の中だけで使う変数 ----
static LogRecord         s_Queue[LOG_QUEUE_SIZE];   // 箱の列
static volatile unsigned s_nHead    = 0;            // 次に書く箱(Push が進める)
static volatile unsigned s_nTail    = 0;            // 次に読む箱(Flush が進める)
static volatile uint32_t s_nDropped = 0;            // 満杯で捨てた数
static LogWriteFunc      s_pWrite   = 0;            // 文字を送る関数

// ---- 下請け関数 ----

// 今の時刻(マイクロ秒)
static uint64_t NowUs (void)
{
#ifdef __circle__
    return CTimer::GetClockTicks64 ();
#else
    auto now = std::chrono::steady_clock::now ().time_since_epoch ();
    return (uint64_t) std::chrono::duration_cast<std::chrono::microseconds> (now).count ();
#endif
}

// 守りを始める(案A/B: 割り込みを止める。案C になったらここを差し替える)
static void Lock (void)
{
#ifdef __circle__
    EnterCritical (IRQ_LEVEL);
#endif
}

// 守りを終える
static void Unlock (void)
{
#ifdef __circle__
    LeaveCritical ();
#endif
}
// ---- 文字を作る下請け関数(Flush 専用) ----

// 記録の種類を、PC に出す名前に変える
// LogKind を増やしたら、ここにも 1 行足すこと
static const char *KindName (LogKind kind)
{
    switch (kind)
    {
    case LogKind::BootDone:      return "BootDone";
    case LogKind::AudioFound:    return "AudioFound";
    case LogKind::AudioNotFound: return "AudioNotFound";
    case LogKind::UsbLost:       return "UsbLost";
    case LogKind::Dropout:       return "Dropout";
    case LogKind::EffectOnOff:   return "EffectOnOff";
    case LogKind::Param:         return "Param";
    case LogKind::Volume:        return "Volume";
    case LogKind::Mode:          return "Mode";
    case LogKind::Latency:       return "Latency";
    case LogKind::ProcTime:      return "ProcTime";
    case LogKind::ClickTimeout:  return "ClickTimeout";
    case LogKind::Debug:         return "Debug";
    }
    return "Unknown";
}

// line の pos 番目に 1 文字書き、次の位置を返す
// 上限を超えそうなら書かない(最後の 1 文字は '\0' 用に空けておく)
static int AppendChar (char *line, int pos, char ch)
{
    if (pos < LOG_LINE_SIZE - 1)
    {
        line[pos] = ch;
        pos++;
    }
    return pos;
}

// 文字列をまるごと書く
static int AppendText (char *line, int pos, const char *text)
{
    while (*text != '\0')
    {
        pos = AppendChar (line, pos, *text);
        text++;
    }
    return pos;
}

// 0 以上の整数を 10 進の文字で書く
static int AppendUnsigned (char *line, int pos, uint64_t value)
{
    char digits[20];                    // uint64_t は最大 20 桁
    int  count = 0;

    do                                  // 下の桁から順に取り出す
    {
        digits[count] = (char) ('0' + value % 10);
        count++;
        value /= 10;
    }
    while (value != 0);                 // do-while なので 0 のときも "0" が出る

    while (count > 0)                   // 逆順に書くと上の桁からになる
    {
        count--;
        pos = AppendChar (line, pos, digits[count]);
    }
    return pos;
}

// 符号付きの整数を書く(マイナスなら '-' を付ける)
static int AppendSigned (char *line, int pos, int32_t value)
{
    int64_t v = value;                  // -2147483648 を反転してもあふれないよう 64 ビットで
    if (v < 0)
    {
        pos = AppendChar (line, pos, '-');
        v = -v;
    }
    return AppendUnsigned (line, pos, (uint64_t) v);
}

// 記録 1 件を "LOG,時刻,種類,a,b,c\n" の 1 行にする。文字数を返す
static int FormatRecord (char *line, const LogRecord &rec)
{
    int pos = 0;
    pos = AppendText     (line, pos, "LOG,");
    pos = AppendUnsigned (line, pos, rec.time_us);
    pos = AppendChar     (line, pos, ',');
    pos = AppendText     (line, pos, KindName (rec.kind));
    pos = AppendChar     (line, pos, ',');
    pos = AppendSigned   (line, pos, rec.a);
    pos = AppendChar     (line, pos, ',');
    pos = AppendSigned   (line, pos, rec.b);
    pos = AppendChar     (line, pos, ',');
    pos = AppendSigned   (line, pos, rec.c);
    pos = AppendChar     (line, pos, '\n');
    line[pos] = '\0';                   // 文字列の終わりの印
    return pos;
}
// ---- Log クラスの中身 ----

void Log::Init (LogWriteFunc write)
{
    s_pWrite   = write;
    s_nHead    = 0;
    s_nTail    = 0;
    s_nDropped = 0;
}

bool Log::Push (LogKind kind, int32_t a, int32_t b, int32_t c)
{
    uint64_t time_us = NowUs ();        // 1. 守る前に時刻を取る

    Lock ();                            // 2.

    unsigned nNext = (s_nHead + 1) & LOG_QUEUE_MASK;   // 3.

    if (nNext == s_nTail)               // 4. 満杯
    {
        s_nDropped = s_nDropped + 1;
        Unlock ();                      //    忘れると Pi が固まる
        return false;
    }

    LogRecord &rec = s_Queue[s_nHead];  // 5. 先に中身を入れる
    rec.time_us = time_us;
    rec.kind    = kind;
    rec.a       = a;
    rec.b       = b;
    rec.c       = c;

    s_nHead = nNext;                    // 6. 最後に head を進める

    Unlock ();                          // 7.
    return true;                        // 8.
}

void Log::Flush (int max_records)
{
    for (int i = 0; i < max_records; i++)
    {
        LogRecord rec;

        Lock ();                        // 1.
        if (s_nTail == s_nHead)         // 2. 空なら終わり
        {
            Unlock ();
            return;
        }
        rec = s_Queue[s_nTail];         // 3. 手元にコピー
        s_nTail = (s_nTail + 1) & LOG_QUEUE_MASK;   // 4. 箱を空ける
        Unlock ();                      // 5.

        char line[LOG_LINE_SIZE];       // 6. 文字にする(守りの外で)
        int  length = FormatRecord (line, rec);

        if (s_pWrite != 0)              // 7. 送る
        {
            s_pWrite (line, length);
        }
    }
}

uint32_t Log::DroppedCount (void)
{
    return s_nDropped;
}