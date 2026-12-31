#pragma once
#include <algorithm>
#include <cstdint>
#include <cstddef>

namespace nightcity {
struct Dice {
  uint32_t state = 0xC0FFEEu;
  uint32_t next() { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state; }
  int d10() { return static_cast<int>(next() % 10u) + 1; }
  int d6() { return static_cast<int>(next() % 6u) + 1; }
};
struct Check { int die; int total; bool success; };
inline Check skillCheck(Dice& dice, int stat, int skill, int dv, int modifier=0) {
  const int die=dice.d10();
  const int total=stat+skill+die+modifier;
  return {die,total,total>=dv};
}
// A tied opposed check is won by the defender.
inline bool opposedCheck(Dice& dice, int attacker, int defender) {
  return attacker+dice.d10() > defender+dice.d10();
}
enum class Weapon : uint8_t { Pistol, SMG, Shotgun, AssaultRifle, SniperRifle, Bow, GrenadeLauncher, RocketLauncher };
enum class Range : uint8_t { R0_6, R7_12, R13_25, R26_50, R51_100, R101_200, R201_400, R401_800 };
inline int rangedDv(Weapon weapon, Range range) {
  static constexpr int dv[8][8]={
    {13,15,20,25,30,30,-1,-1}, {15,13,15,20,25,25,30,-1},
    {13,15,20,25,30,35,-1,-1}, {17,16,15,13,15,20,25,30},
    {30,25,25,20,15,16,17,20}, {15,13,15,17,20,22,-1,-1},
    {16,15,15,17,20,22,25,-1}, {17,16,15,15,20,20,25,30}
  };
  return dv[static_cast<unsigned>(weapon)][static_cast<unsigned>(range)];
}

struct CriticalInjuryRoll { int die1; int die2; int total; };
inline bool criticalInjuryTriggered(const int* damageDice, std::size_t count) {
  int sixes=0;
  for(std::size_t i=0;i<count;++i) if(damageDice[i]==6) ++sixes;
  return sixes>=2;
}
inline CriticalInjuryRoll rollCriticalInjury(Dice& dice) {
  const int a=dice.d6(), b=dice.d6();
  return {a,b,a+b};
}
inline const char* criticalInjuryName(bool head, int total) {
  static constexpr const char* body[11]={
    "Оторванная рука","Оторванная кисть","Разрыв лёгкого","Перелом рёбер",
    "Перелом руки","Инородное тело","Перелом ноги","Разрыв мышц",
    "Травма позвоночника","Раздробленные пальцы","Оторванная нога"
  };
  static constexpr const char* headNames[11]={
    "Потеря глаза","Травма мозга","Повреждение глаза","Сотрясение",
    "Перелом челюсти","Инородное тело","Хлыстовая травма шеи","Трещина черепа",
    "Повреждение уха","Раздавленная трахея","Потеря уха"
  };
  if(total<2||total>12) return "Некорректный результат";
  return head?headNames[total-2]:body[total-2];
}
inline bool criticalInjuryRaisesDeathSavePenalty(bool head, int total) {
  if(head) return total==2||total==3||total==8||total==9||total==11||total==12;
  return total==2||total==3||total==4||total==10||total==12;
}

struct Combatant {
  int hp=30;
  int maxHp=30;
  int armorSp=7;
  int baseDeathSavePenalty=0; // from critical injuries
  int deathSavePenalty=0;     // base + accumulated death-save rolls
  bool dead=false;
};
struct DamageResult {
  int hpDamage=0;
  bool armorReduced=false;
  bool criticalInjuryRequired=false;
};
inline DamageResult applyAttackDamage(Combatant& target, int rolledDamage,
                                      bool ignoresArmor=false, int criticalBonus=0) {
  const bool mortallyWounded=target.hp<=0;
  const int afterArmor=ignoresArmor ? rolledDamage
      : std::max(0, rolledDamage-target.armorSp);
  if (!ignoresArmor && afterArmor>0 && target.armorSp>0) {
    --target.armorSp;
  }
  const int inflicted=std::max(0,afterArmor)+std::max(0,criticalBonus);
  target.hp-=inflicted;
  if (target.hp>target.maxHp) target.hp=target.maxHp;
  const bool through=inflicted>0;
  if (mortallyWounded && through) ++target.deathSavePenalty;
  return {inflicted, !ignoresArmor && afterArmor>0, mortallyWounded && through};
}
// The 5-point critical-injury bonus is direct HP damage: it ignores armor and
// does not reduce armor SP. Use it as criticalBonus in applyAttackDamage().
inline bool deathSave(Dice& dice, int body, Combatant& target) {
  if (target.dead || target.hp>0) return target.hp>0;
  const int roll=dice.d10();
  const bool survived=roll!=10 && roll+target.deathSavePenalty<body;
  ++target.deathSavePenalty; // every death-save attempt makes the next harder
  if (!survived) target.dead=true;
  return survived;
}
inline void recordCriticalInjury(Combatant& target, bool head, int rollTotal) {
  if(criticalInjuryRaisesDeathSavePenalty(head,rollTotal)) {
    ++target.baseDeathSavePenalty;
    ++target.deathSavePenalty;
  }
}
inline void stabilizeAtOneHp(Combatant& target) {
  if (target.dead) return;
  target.hp=1;
  target.deathSavePenalty=target.baseDeathSavePenalty;
}
} // namespace nightcity
