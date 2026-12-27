#pragma once

#include <random>

// ==========================================
// RandomManager - 隔离随机数生成器
//
// 对齐原版 AbstractDungeon 的 13 路独立 RNG 流：
// - 不同用途互不干扰，保证确定性复现
// - 严禁使用全局 RNG
// ==========================================
struct RandomManager {
    std::mt19937 monsterRng;     // 遭遇战抽取
    std::mt19937 mapRng;         // 地图生成
    std::mt19937 eventRng;       // 事件抽取与随机
    std::mt19937 merchantRng;    // 商店商品与价格
    std::mt19937 cardRng;        // 卡牌奖励池
    std::mt19937 treasureRng;    // 宝箱奖励
    std::mt19937 relicRng;       // 遗物池
    std::mt19937 potionRng;      // 药水掉落与抽取
    std::mt19937 monsterHpRng;   // 怪物初始血量区间掷值
    std::mt19937 aiRng;          // 怪物意图决策
    std::mt19937 shuffleRng;     // 洗牌与随机插牌
    std::mt19937 cardRandomRng;  // 战斗内随机目标/随机牌
    std::mt19937 miscRng;        // 其他杂项随机

    explicit RandomManager(unsigned int masterSeed = 1337) {
        std::mt19937 master(masterSeed);
        monsterRng.seed(master());
        mapRng.seed(master());
        eventRng.seed(master());
        merchantRng.seed(master());
        cardRng.seed(master());
        treasureRng.seed(master());
        relicRng.seed(master());
        potionRng.seed(master());
        monsterHpRng.seed(master());
        aiRng.seed(master());
        shuffleRng.seed(master());
        cardRandomRng.seed(master());
        miscRng.seed(master());
    }
};
