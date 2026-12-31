#include "../game/NightCityCampaignSave.h"
#include <cassert>
#include <string>

int main() {
  nightcity::CampaignSave source;
  source.screen=4; source.role=2; source.hp=17; source.armor=5; source.ammo=3;
  source.eddies=240; source.rep=1; source.clue=2; source.turn=7;
  source.enemyHp=9; source.enemyArmor=4; source.medkits=0;
  source.alarm=true; source.finished=false;
  source.log="Начало боя\nПопадание: 6\n";
  const std::string encoded=nightcity::encodeCampaignSave(source);
  nightcity::CampaignSave loaded;
  assert(nightcity::decodeCampaignSave(encoded,loaded));
  assert(loaded.screen==source.screen && loaded.role==source.role);
  assert(loaded.hp==17 && loaded.armor==5 && loaded.ammo==3);
  assert(loaded.eddies==240 && loaded.rep==1 && loaded.clue==2 && loaded.turn==7);
  assert(loaded.enemyHp==9 && loaded.enemyArmor==4 && loaded.medkits==0);
  assert(loaded.alarm && !loaded.finished && loaded.log==source.log);

  nightcity::CampaignSave empty;
  const std::string emptyEncoded=nightcity::encodeCampaignSave(empty);
  nightcity::CampaignSave emptyLoaded;
  assert(nightcity::decodeCampaignSave(emptyEncoded,emptyLoaded));
  assert(emptyLoaded.log.empty() && emptyLoaded.hp==30);

  std::string corrupt=encoded;
  corrupt[corrupt.find("17")]='8';
  nightcity::CampaignSave untouched;
  untouched.hp=99;
  assert(!nightcity::decodeCampaignSave(corrupt,untouched));
  assert(untouched.hp==99);
  assert(!nightcity::decodeCampaignSave("NCR1|broken",untouched));
  return 0;
}
