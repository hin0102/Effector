//pushは音声処理から呼んでよい
//flushは音声処理から呼んではいけない
#ifndef _log_hpp
#define _log_hpp

#include <stdint.h>

enum class LogKind : uint8_t
{
    BootDone,    //起動完了
    AudioFound,     //オーディオデバイスが見つかった
    AudioNotFound,  //オーディオデバイスが見つからなかった
    UsbLost,         //USB接続が切れた
    Dropout,         //ドロップアウト
    EffectOnOff,     //エフェクトのON/OFF
    Param,           //パラメータ変更
    Volume,          //音量の変更
    Mode,            //モードの変更
    Latency,         //遅延一回分
    ProcTime,        //処理時間の統計
    ClickTimeout,    //クリック音が戻らない
    Debug,           //デバッグ
};

struct LogRecord
{
    uint64_t time_us;   
    LogKind  kind;      
    int32_t  a;         //中身の数値１
    int32_t  b;         //中身の数値２
    int32_t  c;         //中身の数値３
};

typedef void (*LogWriteFunc) (const char *text, int length);

class Log
{
public:
    static void Init (LogWriteFunc write);

    static bool Push (LogKind kind, int32_t a = 0, int32_t b = 0, int32_t c = 0);

    static void Flush (int max_records = 1);

    static uint32_t DroppedCount (void);
};

#endif