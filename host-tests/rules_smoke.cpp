#include "../../game/NightCityRules.h"
#include <cassert>
int main() {
  nightcity::Dice dice{12345};
  auto c=nightcity::skillCheck(dice,5,6,15);
  assert(c.die>=1 && c.die<=10);
  assert(c.total==5+6+c.die);
  assert(nightcity::rangedDv(nightcity::Weapon::AssaultRifle,nightcity::Range::R26_50)==13);
  assert(nightcity::rangedDv(nightcity::Weapon::Pistol,nightcity::Range::R201_400)==-1);
  nightcity::Combatant target; target.hp=0;
  const int before=target.deathSavePenalty;
  nightcity::applyDamage(target,3,true);
  assert(target.deathSavePenalty==before+1);
}
