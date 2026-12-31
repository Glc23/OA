#include "../game/NightCityRules.h"
#include <cassert>
int main() {
  nightcity::Dice dice{12345};
  const auto check=nightcity::skillCheck(dice,5,6,15);
  assert(check.die>=1 && check.die<=10);
  assert(check.total==5+6+check.die);
  assert(nightcity::rangedDv(nightcity::Weapon::AssaultRifle,nightcity::Range::R26_50)==13);
  assert(nightcity::rangedDv(nightcity::Weapon::Pistol,nightcity::Range::R201_400)==-1);

  nightcity::Combatant target;
  target.hp=30; target.armorSp=7;
  auto blocked=nightcity::applyAttackDamage(target,7);
  assert(blocked.hpDamage==0 && target.hp==30 && target.armorSp==7);
  auto penetrated=nightcity::applyAttackDamage(target,10);
  assert(penetrated.hpDamage==3 && target.hp==27 && target.armorSp==6);
  auto crit=nightcity::applyAttackDamage(target,0,false,5);
  assert(crit.hpDamage==5 && target.hp==22 && target.armorSp==6);

  nightcity::Combatant dying;
  dying.hp=0; dying.armorSp=7;
  auto stopped=nightcity::applyAttackDamage(dying,7);
  assert(stopped.hpDamage==0 && !stopped.criticalInjuryRequired && dying.deathSavePenalty==0);
  auto hit=nightcity::applyAttackDamage(dying,8);
  assert(hit.hpDamage==1 && hit.criticalInjuryRequired && dying.deathSavePenalty==1);
  nightcity::stabilizeAtOneHp(dying);
  assert(dying.hp==1 && dying.deathSavePenalty==dying.baseDeathSavePenalty);

  nightcity::Combatant dying2;
  dying2.hp=0;
  bool passed=false;
  for(int i=0;i<100 && !dying2.dead;i++) passed=nightcity::deathSave(dice,8,dying2);
  assert(dying2.dead || passed);
}
