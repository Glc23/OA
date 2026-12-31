#pragma once
#include <algorithm>
#include <cstdint>
#include <cstddef>

namespace nightcity {
struct Dice {
  uint32_t state = 0xC0FFEEu;
  uint32_t next() { if(state==0) state=0xC0FFEEu; state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state; }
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
  const unsigned w=static_cast<unsigned>(weapon), r=static_cast<unsigned>(range);
  if(w>=8||r>=8) return -1;
  return dv[w][r];
}


inline int rollInitiative(Dice& dice, int ref) { return ref+dice.d10(); }
inline void rerollInitiativeTie(Dice& dice, int refA, int refB, int& totalA, int& totalB) {
  while(totalA==totalB) { totalA=rollInitiative(dice,refA); totalB=rollInitiative(dice,refB); }
}
struct InitiativeOrder {
  int first = 0;
  int second = 0;
  bool firstIsA = true;
};
inline InitiativeOrder rollInitiativeOrder(Dice& dice, int refA, int refB) {
  int a=rollInitiative(dice,refA);
  int b=rollInitiative(dice,refB);
  rerollInitiativeTie(dice,refA,refB,a,b);
  return a>b ? InitiativeOrder{a,b,true} : InitiativeOrder{b,a,false};
}
struct CombatTurn {
  int movementRemaining;
  bool standardActionAvailable=true;
  bool movementStarted=false;
  explicit CombatTurn(int moveStat) : movementRemaining(std::max(0,moveStat)*2) {}
  bool spendMovement(int metres) {
    if(metres<0 || metres>movementRemaining) return false;
    movementStarted=true;
    movementRemaining-=metres;
    return true;
  }
  bool spendStandardAction() {
    if(!standardActionAvailable) return false;
    standardActionAvailable=false;
    return true;
  }
  // Run is the standard action that grants a second MOVE x 2 movement.
  bool spendRun(int moveStat) {
    if(!movementStarted || !spendStandardAction()) return false;
    movementRemaining+=std::max(0,moveStat)*2;
    return true;
  }
};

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

struct WeaponDamageRoll { int diceCount; int total; bool critical; };
inline WeaponDamageRoll rollWeaponDamage(Dice& dice, Weapon weapon) {
  static constexpr int count[8]={2,2,5,5,5,4,6,8};
  const unsigned index=static_cast<unsigned>(weapon);
  if(index>=8) return {0,0,false};
  const int n=count[index];
  int total=0, sixes=0;
  for(int i=0;i<n;++i) { const int face=dice.d6(); total+=face; if(face==6) ++sixes; }
  return {n,total,sixes>=2};
}
inline bool rangedAttackHitsDv(int total, int dv) { return dv>=0 && total>=dv; }
struct RangedAttackResult {
  int attackRoll=0;
  int defenderRoll=0;
  int dv=0;
  bool hit=false;
  WeaponDamageRoll damage{0,0,false};
  DamageResult applied{0,false,false};
};
inline RangedAttackResult resolveRangedAttack(Dice& dice, Weapon weapon, Range range,
    int attackerRef, int weaponSkill, Combatant& target, int targetRef,
    int targetDex, int evasionSkill, bool defenderChoosesDodge) {
  RangedAttackResult result;
  result.dv=rangedDv(weapon,range);
  if(result.dv<0) return result;
  result.attackRoll=attackerRef+weaponSkill+dice.d10();
  if(defenderChoosesDodge && targetRef>=8) {
    result.defenderRoll=targetDex+evasionSkill+dice.d10();
    result.hit=result.attackRoll>result.defenderRoll;
  } else {
    result.hit=rangedAttackHitsDv(result.attackRoll,result.dv);
  }
  if(!result.hit) return result;
  result.damage=rollWeaponDamage(dice,weapon);
  result.applied=applyAttackDamage(target,result.damage.total,false,result.damage.critical?5:0);
  return result;
}

inline bool deathSave(Dice& dice, int body, Combatant& target) {
  if (target.dead || target.hp>0) return target.hp>0;
  const int roll=dice.d10();
  const bool survived=roll!=10 && roll+target.deathSavePenalty<=body;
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

enum class CombatPhase : uint8_t { PlayerTurn, EnemyTurn, RoundComplete, CombatOver };
struct ActionBudget {
  int moveStat=0;
  int movementRemaining=0;
  bool standardAvailable=true;
  bool runUsed=false;
  bool movementStarted=false;
  explicit ActionBudget(int move=5) : moveStat(std::max(0,move)), movementRemaining(std::max(0,move)*2) {}
  bool move(int metres) {
    if(metres<0 || metres>movementRemaining) return false;
    movementRemaining-=metres;
    movementStarted=true;
    return true;
  }
  bool standard() {
    if(!standardAvailable) return false;
    standardAvailable=false;
    return true;
  }
  bool run() {
    if(runUsed || !movementStarted || !standard()) return false;
    runUsed=true;
    movementRemaining+=moveStat*2;
    return true;
  }
  void reset() { movementRemaining=moveStat*2; standardAvailable=true; runUsed=false; movementStarted=false; }
};
struct CombatRound {
  CombatPhase phase=CombatPhase::PlayerTurn;
  int round=1;
  int playerMove=5;
  int enemyMove=5;
  ActionBudget player{5};
  ActionBudget enemy{5};
  bool playerFirst=true;
  bool playerActed=false;
  bool enemyActed=false;
  explicit CombatRound(int move=5, bool first=true)
    : playerMove(std::max(0,move)), player(playerMove), playerFirst(first) {
    phase=first?CombatPhase::PlayerTurn:CombatPhase::EnemyTurn;
  }
  bool playerStandardAction() {
    if(phase!=CombatPhase::PlayerTurn || !player.standard()) return false;
    playerActed=true;
    return true;
  }
  bool playerRun() {
    if(phase!=CombatPhase::PlayerTurn || !player.run()) return false;
    playerActed=true;
    return true;
  }
  bool playerMoveMetres(int metres) {
    return phase==CombatPhase::PlayerTurn && player.move(metres);
  }
  bool finishPlayerTurn() {
    if(phase!=CombatPhase::PlayerTurn) return false;
    if(playerFirst) {
      phase=CombatPhase::EnemyTurn;
      enemy.reset();
      return true;
    }
    // When the enemy has initiative, the player's turn closes the round.
    ++round;
    player.reset(); enemy.reset();
    playerActed=false; enemyActed=false;
    phase=CombatPhase::EnemyTurn;
    return true;
  }
  bool enemyMoveMetres(int metres) {
    return phase==CombatPhase::EnemyTurn && enemy.move(metres);
  }
  bool enemyStandardAction() {
    if(phase!=CombatPhase::EnemyTurn || !enemy.standard()) return false;
    enemyActed=true;
    return true;
  }
  bool finishEnemyTurn(bool combatOver=false) {
    if(phase!=CombatPhase::EnemyTurn) return false;
    if(combatOver) { phase=CombatPhase::CombatOver; return true; }
    if(!playerFirst) {
      // The first actor's turn is followed by the other combatant in the same round.
      player.reset();
      phase=CombatPhase::PlayerTurn;
      return true;
    }
    ++round;
    player.reset(); enemy.reset();
    playerActed=false; enemyActed=false;
    phase=CombatPhase::PlayerTurn;
    return true;
  }
};

struct CharacterStats {
  int intStat=5, ref=5, dex=5, tech=5, cool=5, will=5, luck=5, move=5, body=5, emp=5;
  bool valid() const {
    return intStat>=1&&intStat<=10&&ref>=1&&ref<=10&&dex>=1&&dex<=10&&
      tech>=1&&tech<=10&&cool>=1&&cool<=10&&will>=1&&will<=10&&
      luck>=1&&luck<=10&&move>=1&&move<=10&&body>=1&&body<=10&&emp>=0&&emp<=10;
  }
};
enum class SkillId : uint8_t { Handgun, ShoulderArms, Brawling, Melee, Evasion, Athletics, Stealth, Perception, Concentration, FirstAid };
struct SkillRanks {
  int handgun=0, shoulderArms=0, brawling=0, melee=0, evasion=0, athletics=0;
  int stealth=0, perception=0, concentration=0, firstAid=0;
  bool valid() const {
    return handgun>=0&&handgun<=10&&shoulderArms>=0&&shoulderArms<=10&&
      brawling>=0&&brawling<=10&&melee>=0&&melee<=10&&
      evasion>=0&&evasion<=10&&athletics>=0&&athletics<=10&&
      stealth>=0&&stealth<=10&&perception>=0&&perception<=10&&
      concentration>=0&&concentration<=10&&firstAid>=0&&firstAid<=10;
  }
};
inline int skillRank(const SkillRanks& s, SkillId id) {
  switch(id) {
    case SkillId::Handgun:return s.handgun;
    case SkillId::ShoulderArms:return s.shoulderArms;
    case SkillId::Brawling:return s.brawling;
    case SkillId::Melee:return s.melee;
    case SkillId::Evasion:return s.evasion;
    case SkillId::Athletics:return s.athletics;
    case SkillId::Stealth:return s.stealth;
    case SkillId::Perception:return s.perception;
    case SkillId::Concentration:return s.concentration;
    case SkillId::FirstAid:return s.firstAid;
  }
  return 0;
}
inline int skillBaseStat(const CharacterStats& s, SkillId id) {
  switch(id) {
    case SkillId::Handgun: case SkillId::ShoulderArms:return s.ref;
    case SkillId::Brawling: case SkillId::Melee: case SkillId::Evasion:
    case SkillId::Athletics: case SkillId::Stealth:return s.dex;
    case SkillId::Perception:return s.intStat;
    case SkillId::Concentration:return s.will;
    case SkillId::FirstAid:return s.tech;
  }
  return 0;
}
inline Check skillCheck(Dice& dice, const CharacterStats& stats,
                        const SkillRanks& ranks, SkillId id, int dv, int modifier=0) {
  return skillCheck(dice,skillBaseStat(stats,id),skillRank(ranks,id),dv,modifier);
}
struct InjuryState {
  uint16_t bodyMask=0;
  uint16_t headMask=0;
  int deathSavePenalty=0;
  bool stabilized=false;
};
inline bool recordCriticalInjury(Combatant& target, InjuryState& state, bool head, int total) {
  if(total<2||total>12) return false;
  const uint16_t bit=static_cast<uint16_t>(1u<<(total-2));
  uint16_t& mask=head?state.headMask:state.bodyMask;
  const bool fresh=(mask&bit)==0;
  mask=static_cast<uint16_t>(mask|bit);
  if(fresh && criticalInjuryRaisesDeathSavePenalty(head,total)) {
    ++target.baseDeathSavePenalty;
    ++target.deathSavePenalty;
    ++state.deathSavePenalty;
  }
  return fresh;
}
enum class AttackMode : uint8_t { SingleShot, Melee, Autofire, SuppressiveFire, Explosive };
struct AttackResolution {
  bool hit=false;
  int attackTotal=0;
  int targetNumber=0;
  int damage=0;
  int hits=0;
  DamageResult applied{0,false,false};
};
inline AttackResolution resolveMeleeAttack(Dice& dice, int attackerStat, int skill,
    int defenderRef, int defenderDex, int evasion, Combatant& target, int damageDice=2) {
  AttackResolution r;
  r.attackTotal=attackerStat+skill+dice.d10();
  r.targetNumber=defenderRef>=8 ? defenderDex+evasion+dice.d10() : 0;
  r.hit=defenderRef>=8 ? r.attackTotal>r.targetNumber : r.attackTotal>=defenderRef+10;
  if(!r.hit) return r;
  int sixes=0;
  for(int i=0;i<std::max(0,std::min(20,damageDice));++i) { const int d=dice.d6(); r.damage+=d; if(d==6) ++sixes; }
  r.applied=applyAttackDamage(target,r.damage,true,sixes>=2?5:0);
  r.hits=1;
  return r;
}
inline AttackResolution resolveAutofire(Dice& dice, int attackerStat, int skill,
    int dv, int bullets, Combatant& target) {
  AttackResolution r;
  if(bullets<1) return r;
  r.attackTotal=attackerStat+skill+dice.d10();
  r.targetNumber=dv;
  r.hit=r.attackTotal>=dv;
  if(!r.hit) return r;
  r.hits=std::min(10,bullets);
  for(int i=0;i<r.hits*2;++i) r.damage+=dice.d6();
  r.applied=applyAttackDamage(target,r.damage);
  return r;
}
inline bool resolveSuppressiveFire(Dice& dice, int attackerStat, int skill, int concentration) {
  const int attack=attackerStat+skill+dice.d10();
  const int resist=concentration+dice.d10();
  return attack>resist;
}
inline AttackResolution resolveExplosiveAttack(Dice& dice, int damageDice,
    bool ignoresArmor, Combatant& target) {
  AttackResolution r;
  r.hit=true; r.hits=1;
  int sixes=0;
  for(int i=0;i<std::max(0,std::min(20,damageDice));++i) { const int d=dice.d6(); r.damage+=d; if(d==6) ++sixes; }
  r.applied=applyAttackDamage(target,r.damage,ignoresArmor,sixes>=2?5:0);
  return r;
}

} // namespace nightcity
