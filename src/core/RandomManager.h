#pragma once

#include <array>
#include <cstdint>
#include <limits>

class SplitMix64 {
public:
    explicit constexpr SplitMix64(uint64_t seed) : state_(seed) {}

    constexpr uint64_t next() {
        uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }

private:
    uint64_t state_;
};

// 16 字节 xoshiro128++，满足 C++17 UniformRandomBitGenerator
class FastRng {
public:
    using result_type = uint32_t;

    explicit constexpr FastRng(uint64_t seed = 1337) : s_{0, 0, 0, 0} {
        SplitMix64 sm(seed);
        uint64_t a = sm.next();
        uint64_t b = sm.next();
        s_[0] = static_cast<uint32_t>(a);
        s_[1] = static_cast<uint32_t>(a >> 32);
        s_[2] = static_cast<uint32_t>(b);
        s_[3] = static_cast<uint32_t>(b >> 32);
    }

    static constexpr result_type min() { return std::numeric_limits<result_type>::min(); }
    static constexpr result_type max() { return std::numeric_limits<result_type>::max(); }

    constexpr result_type operator()() {
        const uint32_t result = rotl(s_[0] + s_[3], 7) + s_[0];
        const uint32_t t = s_[1] << 9;

        s_[2] ^= s_[0];
        s_[3] ^= s_[1];
        s_[1] ^= s_[2];
        s_[0] ^= s_[3];

        s_[2] ^= t;
        s_[3] = rotl(s_[3], 11);
        return result;
    }

private:
    static constexpr uint32_t rotl(uint32_t x, int k) {
        return (x << k) | (x >> (32 - k));
    }

    std::array<uint32_t, 4> s_;
};

using RngEngine = FastRng;

// ==========================================
// RandomManager - 隔离随机数生成器
//
// 对齐原版 AbstractDungeon 的 13 路独立 RNG 流：
// - 不同用途互不干扰，保证确定性复现
// - 严禁使用全局 RNG
// ==========================================
struct RandomManager {
    RngEngine monsterRng;     // 遭遇战抽取
    RngEngine mapRng;         // 地图生成
    RngEngine eventRng;       // 事件抽取与随机
    RngEngine merchantRng;    // 商店商品与价格
    RngEngine cardRng;        // 卡牌奖励池
    RngEngine treasureRng;    // 宝箱奖励
    RngEngine relicRng;       // 遗物池
    RngEngine potionRng;      // 药水掉落与抽取
    RngEngine monsterHpRng;   // 怪物初始血量区间掷值
    RngEngine aiRng;          // 怪物意图决策
    RngEngine shuffleRng;     // 洗牌与随机插牌
    RngEngine cardRandomRng;  // 战斗内随机目标/随机牌
    RngEngine miscRng;        // 其他杂项随机

    explicit RandomManager(unsigned int masterSeed = 1337)
        : RandomManager(SplitMix64{masterSeed}) {}

private:
    explicit RandomManager(SplitMix64&& master)
        : monsterRng(master.next()),
          mapRng(master.next()),
          eventRng(master.next()),
          merchantRng(master.next()),
          cardRng(master.next()),
          treasureRng(master.next()),
          relicRng(master.next()),
          potionRng(master.next()),
          monsterHpRng(master.next()),
          aiRng(master.next()),
          shuffleRng(master.next()),
          cardRandomRng(master.next()),
          miscRng(master.next()) {}
};
