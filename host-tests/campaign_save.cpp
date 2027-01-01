#include "../game/NightCityCampaignSave.h"
#include <cassert>
#include <string>
#include <vector>
#include <cstdio>

static unsigned legacyChecksum(const std::string& value) {
  unsigned hash=2166136261u;
  for(unsigned char ch:value) { hash^=ch; hash*=16777619u; }
  return hash;
}
static std::string makeLegacy(const nightcity::CampaignSave& source,int version) {
  const std::string current=nightcity::encodeCampaignSave(source);
  const size_t checksumAt=current.rfind('|');
  std::vector<std::string> fields;
  size_t pos=0;
  while(pos<checksumAt) {
    size_t next=current.find('|',pos);
    if(next==std::string::npos||next>checksumAt) next=checksumAt;
    fields.push_back(current.substr(pos,next-pos)); pos=next+1;
  }
  std::string payload=version==3?"NCR3":"NCR4";
  for(int i=1;i<=53;++i) payload+="|"+fields[i];
  if(version==4) {
    for(int i : {0,1,3,4,5,6,7,8,9,10}) payload+="|"+fields[54+i];
    for(int i : {0,1,3,4,5,6,7,8,9,10}) payload+="|"+fields[67+i];
  }
  payload+="|";
  char sum[16]; std::snprintf(sum,sizeof(sum),"|%08x",legacyChecksum(payload.c_str()));
  // Recompute over payload without relying on the temporary trailing separator.
  const unsigned checksum=legacyChecksum(payload);
  std::snprintf(sum,sizeof(sum),"|%08x",checksum);
  return payload+sum;
}


int main() {
  nightcity::CampaignSave source;
  source.screen=4; source.role=2; source.hp=17; source.armor=5; source.ammo=3;
  source.eddies=240; source.rep=1; source.clue=2; source.turn=7;
  source.enemyHp=9; source.enemyArmor=4; source.medkits=0;
  source.alarm=true; source.finished=false;
  source.combatRound=5; source.combatPhase=1;
  source.playerMoveRemaining=4; source.enemyMoveRemaining=7;
  source.playerInitiative=17; source.enemyInitiative=13;
  source.playerActsFirst=true; source.playerStandardAvailable=false;
  source.enemyStandardAvailable=true; source.diceState=0x1234ABCDu;
  source.playerDeathSavePenalty=3; source.playerBaseDeathSavePenalty=1;
  source.enemyDeathSavePenalty=2; source.playerDead=false; source.enemyDead=true;
  source.playerStats[1]=8; source.enemyStats[8]=7;
  source.playerBodyInjuries=0x12; source.playerHeadInjuries=0x04;
  source.enemyBodyInjuries=0x20; source.enemyHeadInjuries=0x08;
  source.playerSkills[1]=6; source.playerSkills[2]=5; source.playerSkills[7]=4;
  source.enemySkills[1]=3; source.enemySkills[5]=2;
  source.log="Начало боя\\nПопадание: 6\\n";
  const std::string encoded=nightcity::encodeCampaignSave(source);
  nightcity::CampaignSave loaded;
  assert(nightcity::decodeCampaignSave(encoded,loaded));
  assert(loaded.screen==source.screen && loaded.role==source.role);
  assert(loaded.hp==17 && loaded.armor==5 && loaded.ammo==3);
  assert(loaded.eddies==240 && loaded.rep==1 && loaded.clue==2 && loaded.turn==7);
  assert(loaded.enemyHp==9 && loaded.enemyArmor==4 && loaded.medkits==0);
  assert(loaded.alarm && !loaded.finished && loaded.log==source.log);
  assert(loaded.combatRound==5 && loaded.combatPhase==1);
  assert(loaded.playerMoveRemaining==4 && loaded.enemyMoveRemaining==7);
  assert(loaded.playerInitiative==17 && loaded.enemyInitiative==13);
  assert(loaded.playerActsFirst && !loaded.playerStandardAvailable && loaded.enemyStandardAvailable);
  assert(loaded.diceState==0x1234ABCDu);
  assert(loaded.playerDeathSavePenalty==3 && loaded.playerBaseDeathSavePenalty==1);
  assert(loaded.enemyDeathSavePenalty==2 && !loaded.playerDead && loaded.enemyDead);
  assert(loaded.playerStats[1]==8 && loaded.enemyStats[8]==7);
  assert(loaded.playerBodyInjuries==0x12 && loaded.playerHeadInjuries==0x04);
  assert(loaded.enemyBodyInjuries==0x20 && loaded.enemyHeadInjuries==0x08);
  assert(loaded.playerSkills[1]==6 && loaded.playerSkills[2]==5 && loaded.playerSkills[7]==4);
  assert(loaded.enemySkills[1]==3 && loaded.enemySkills[5]==2);
  bool usedBackup=false;
  assert(nightcity::recoverCampaignSave("damaged",encoded,loaded,&usedBackup));
  assert(usedBackup && loaded.playerDeathSavePenalty==3);
  assert(nightcity::recoverCampaignSave(encoded,"damaged",loaded,&usedBackup));
  assert(!usedBackup);

  nightcity::CampaignSave empty;
  const std::string emptyEncoded=nightcity::encodeCampaignSave(empty);
  nightcity::CampaignSave emptyLoaded;
  assert(nightcity::decodeCampaignSave(emptyEncoded,emptyLoaded));
  assert(emptyLoaded.log.empty() && emptyLoaded.hp==30);

  // Older NCR3/NCR4 saves migrate in-memory to NCR7; NCR5/NCR6 retain their legacy layouts.
  for(int version : {3,4}) {
    const std::string legacy=makeLegacy(source,version);
    nightcity::CampaignSave migrated;
    assert(nightcity::decodeCampaignSave(legacy,migrated));
    assert(migrated.hp==source.hp && migrated.playerStats[1]==source.playerStats[1]);
    if(version==3) {
      for(int i=0;i<11;++i) assert(migrated.playerSkills[i]==0 && migrated.enemySkills[i]==0);
    } else {
      assert(migrated.playerSkills[1]==source.playerSkills[1]);
      assert(migrated.playerSkills[2]==0); // New Autofire rank.
      assert(migrated.playerSkills[8]==source.playerSkills[8]);
      assert(migrated.enemySkills[1]==source.enemySkills[1]);
      assert(migrated.enemySkills[2]==0);
    }
    assert(nightcity::decodeCampaignSave(nightcity::encodeCampaignSave(migrated),emptyLoaded));
  }

  std::string corrupt=encoded;
  corrupt[corrupt.find("17")]='8';
  nightcity::CampaignSave untouched;
  untouched.hp=99;
  assert(!nightcity::decodeCampaignSave(corrupt,untouched));
  assert(untouched.hp==99);
  assert(!nightcity::decodeCampaignSave("NCR1|broken",untouched));
  return 0;
}
