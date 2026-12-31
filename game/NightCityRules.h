#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>

namespace nightcity {
struct Dice {
  uint32_t state = 0xC0FFEEu;
  uint32_t next() { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state; }
  int d10() { return static_cast<int>(next() % 10u) + 1; }
  int d6() { return static_cast<int>(next() % 6u) + 1; }
};
struct Check { int die; int total; bool success; };
inline Check skillCheck(Dice& dice, int stat, int skill, int dv, int modifier=0) {
  const int die=dice.d10(); const int total=stat+skill+die+modifier;
  return {die,total,total>=dv};
}
inline bool opposedCheck(Dice& dice, int a, int b) {
  const int left=a+dice.d10(), right=b+dice.d10();
  return left>right; // defender wins ties
}
enum class Weapon : uint8_t { Pistol, SMG, Shotgun, AssaultRifle, SniperRifle, Bow, GrenadeLauncher, RocketLauncher };
enum class Range : uint8_t { R0_6, R7_12, R13_25, R26_50, R51_100, R101_200, R201_400, R401_800 };
inline int rangedDv(Weapon w, Range r) {
  static constexpr int dv[8][8]={
    {13,15,20,25,30,30,-1,-1}, {15,13,15,20,25,25,30,-1},
    {13,15,20,25,30,35,-1,-1}, {17,16,15,13,15,20,25,30},
    {30,25,25,20,15,16,17,20}, {15,13,15,17,20,22,-1,-1},
    {16,15,15,17,20,22,25,-1}, {17,16,15,15,20,20,25,30}
  };
  return dv[static_cast<unsigned>(w)][static_cast<unsigned>(r)];
}
struct Combatant { int hp=30; int deathSavePenalty=0; int armor=7; bool seriouslyWounded=false; };
inline int applyDamage(Combatant& c, int damage, bool armorPiercing=false) {
  const bool alreadyMortallyWounded=c.hp<=0;
  const int absorbed=armorPiercing?0:std::min(c.armor,damage);
  const int inflicted=std::max(0,damage-absorbed);
  c.hp-=inflicted;
  if(alreadyMortallyWounded && inflicted>0) ++c.deathSavePenalty;
  c.seriouslyWounded=c.hp<=15;
  return inflicted;
}
inline bool deathSave(Dice& dice, int body, Combatant& c) {
  const bool passed=dice.d10()+body>=c.deathSavePenalty+1;
  if(passed) c.deathSavePenalty=0; else ++c.deathSavePenalty;
  return passed;
}
} // namespace nightcity
