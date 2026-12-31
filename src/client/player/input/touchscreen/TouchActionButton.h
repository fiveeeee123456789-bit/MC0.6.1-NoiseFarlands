#ifndef NET_MINECRAFT_CLIENT_PLAYER_INPUT_TOUCHSCREEN__TouchActionButton_H__
#define NET_MINECRAFT_CLIENT_PLAYER_INPUT_TOUCHSCREEN__TouchActionButton_H__

// 一个触控动作键：按下事件会被锁存到下一次 poll()，所以快速点按不会丢。
class TouchActionButton
{
public:
    enum Action { NONE, PRESS, HOLD, REPEAT };

    TouchActionButton() { reset(); }
    void reset() { _held = _pending = false; _wait = 0; }

    // 每个游戏刻由触控扫描调用。down: 手指仍按着；pressed: 本刻内发生过按下
    void update(bool down, bool pressed) {
        if (pressed || (down && !_held)) _pending = true;
        _held = down;
    }

    // repeatTicks > 0: 按住时每隔这么多刻返回 REPEAT；否则按住期间持续返回 HOLD
    Action poll(int repeatTicks) {
        if (_pending) { _pending = false; _wait = repeatTicks; return PRESS; }
        if (!_held) return NONE;
        if (repeatTicks <= 0) return HOLD;
        if (--_wait > 0) return NONE;
        _wait = repeatTicks;
        return REPEAT;
    }

    bool held() const { return _held; }

private:
    bool _held, _pending;
    int _wait;
};

#endif
