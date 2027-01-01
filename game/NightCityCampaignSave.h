#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace nightcity {
struct CampaignSave {
  int version=7;
  int screen=0, role=0, hp=30, armor=7, ammo=8, eddies=120, rep=0;
  int clue=0, turn=0, enemyHp=18, enemyArmor=7, medkits=1;
  bool alarm=false, finished=false;
  bool pendingNoActionNextTurn=false, pendingNoMoveNextTurn=false;
  int combatRound=1, combatPhase=0;
  int playerMoveRemaining=10, enemyMoveRemaining=10;
  int playerInitiative=0, enemyInitiative=0;
  bool playerActsFirst=true, playerStandardAvailable=true, enemyStandardAvailable=true;
  uint32_t diceState=0xC0FFEEu;
  int playerDeathSavePenalty=0, playerBaseDeathSavePenalty=0, enemyDeathSavePenalty=0;
  bool playerDead=false, enemyDead=false;
  int playerStats[10]={5,5,5,5,5,5,5,5,5,5};
  int enemyStats[10]={5,5,5,5,5,5,5,5,5,5};
  uint16_t playerBodyInjuries=0, playerHeadInjuries=0, enemyBodyInjuries=0, enemyHeadInjuries=0;
  int playerSkills[13]={0,0,0,0,0,0,0,0,0,0,0,0,0};
  int enemySkills[13]={0,0,0,0,0,0,0,0,0,0,0,0,0};
  std::string log;
};
inline uint32_t saveChecksum(const std::string& value) {
  uint32_t hash=2166136261u;
  for(unsigned char c:value) { hash^=c; hash*=16777619u; }
  return hash;
}
inline std::string encodeCampaignSave(const CampaignSave& s) {
  std::string p="NCR7";
  const int base[]={s.screen,s.role,s.hp,s.armor,s.ammo,s.eddies,s.rep,s.clue,s.turn,
    s.enemyHp,s.enemyArmor,s.medkits,s.alarm?1:0,s.finished?1:0,s.combatRound,s.combatPhase,
    s.playerMoveRemaining,s.enemyMoveRemaining,s.playerInitiative,s.enemyInitiative,
    s.playerActsFirst?1:0,s.playerStandardAvailable?1:0,s.enemyStandardAvailable?1:0};
  for(int v:base) { p+="|"; p+=std::to_string(v); }
  p+="|"+std::to_string(static_cast<unsigned long>(s.diceState));
  p+="|"+std::to_string(s.playerDeathSavePenalty)+"|"+std::to_string(s.playerBaseDeathSavePenalty);
  p+="|"+std::to_string(s.enemyDeathSavePenalty)+"|"+std::to_string(s.playerDead?1:0);
  p+="|"+std::to_string(s.enemyDead?1:0);
  p+="|"+std::to_string(s.playerBodyInjuries)+"|"+std::to_string(s.playerHeadInjuries);
  p+="|"+std::to_string(s.enemyBodyInjuries)+"|"+std::to_string(s.enemyHeadInjuries);
  for(int v:s.playerStats) p+="|"+std::to_string(v);
  for(int v:s.enemyStats) p+="|"+std::to_string(v);
  for(int v:s.playerSkills) p+="|"+std::to_string(v);
  for(int v:s.enemySkills) p+="|"+std::to_string(v);
  p+="|"+std::to_string(s.pendingNoActionNextTurn?1:0);
  p+="|"+std::to_string(s.pendingNoMoveNextTurn?1:0);
  p+="|";
  for(unsigned char ch:s.log) {
    if(ch=='%') p+="%25"; else if(ch=='\n') p+="%0A"; else if(ch=='\r') p+="%0D";
    else if(ch=='|') p+="%7C"; else p.push_back(static_cast<char>(ch));
  }
  char sum[16]; std::snprintf(sum,sizeof(sum),"|%08x",saveChecksum(p)); p+=sum;
  return p;
}
inline bool decodeCampaignSave(const std::string& data, CampaignSave& out) {
  const size_t checksumAt=data.rfind('|');
  if(checksumAt==std::string::npos || data.size()-checksumAt!=9) return false;
  char* end=nullptr;
  const unsigned long checksum=std::strtoul(data.c_str()+checksumAt+1,&end,16);
  if(!end||*end!='\0'||checksum!=saveChecksum(data.substr(0,checksumAt))) return false;
  std::vector<std::string> f;
  size_t pos=0;
  while(pos<checksumAt) {
    size_t next=data.find('|',pos);
    if(next==std::string::npos||next>checksumAt) next=checksumAt;
    f.push_back(data.substr(pos,next-pos)); pos=next+1;
  }
  // NCR3 has no skills; NCR4 has ten ranks, NCR5 eleven; NCR6 adds pending injury restrictions.
  const int numericCount=f[0]=="NCR3"?53:(f[0]=="NCR4"?73:(f[0]=="NCR5"?75:(f[0]=="NCR6"?77:(f[0]=="NCR7"?81:0))));
  if(numericCount==0) return false;
  if(f.size()==static_cast<size_t>(numericCount+1)) f.push_back("");
  if(f.size()!=static_cast<size_t>(numericCount+2)) return false;
  long long v[81]={};
  for(int i=1;i<=numericCount;++i) {
    char* e=nullptr; v[i-1]=std::strtoll(f[i].c_str(),&e,10);
    const long long limit=(i==24)?4294967295LL:1000000LL;
    if(!e||*e!='\0'||v[i-1]<-1000000||v[i-1]>limit) return false;
  }
  if(v[0]<0||v[0]>6||v[12]<0||v[12]>1||v[13]<0||v[13]>1||
     v[14]<1||v[14]>1000000||v[15]<0||v[15]>3||
     v[20]<0||v[20]>1||v[21]<0||v[21]>1||v[22]<0||v[22]>1||
     v[24]<0||v[24]>100||v[25]<0||v[25]>100||v[26]<0||v[26]>100||
     v[27]<0||v[27]>1||v[28]<0||v[28]>1||
     v[29]<0||v[29]>2047||v[30]<0||v[30]>2047||
     v[31]<0||v[31]>2047||v[32]<0||v[32]>2047) return false;
  CampaignSave s;
  s.screen=v[0]; s.role=v[1]; s.hp=v[2]; s.armor=v[3]; s.ammo=v[4]; s.eddies=v[5];
  s.rep=v[6]; s.clue=v[7]; s.turn=v[8]; s.enemyHp=v[9]; s.enemyArmor=v[10]; s.medkits=v[11];
  s.alarm=v[12]!=0; s.finished=v[13]!=0; s.combatRound=v[14]; s.combatPhase=v[15];
  s.playerMoveRemaining=v[16]; s.enemyMoveRemaining=v[17]; s.playerInitiative=v[18]; s.enemyInitiative=v[19];
  s.playerActsFirst=v[20]!=0; s.playerStandardAvailable=v[21]!=0; s.enemyStandardAvailable=v[22]!=0;
  if(v[23]<0||static_cast<unsigned long long>(v[23])>0xFFFFFFFFull) return false;
  s.diceState=static_cast<uint32_t>(v[23]);
  s.playerDeathSavePenalty=v[24]; s.playerBaseDeathSavePenalty=v[25]; s.enemyDeathSavePenalty=v[26];
  s.playerDead=v[27]!=0; s.enemyDead=v[28]!=0;
  s.playerBodyInjuries=static_cast<uint16_t>(v[29]); s.playerHeadInjuries=static_cast<uint16_t>(v[30]);
  s.enemyBodyInjuries=static_cast<uint16_t>(v[31]); s.enemyHeadInjuries=static_cast<uint16_t>(v[32]);
  for(int i=0;i<10;++i) {
    if(v[33+i]<0||v[33+i]>10||v[43+i]<0||v[43+i]>10) return false;
    s.playerStats[i]=static_cast<int>(v[33+i]); s.enemyStats[i]=static_cast<int>(v[43+i]);
  }
  if(numericCount==75 || numericCount==77 || numericCount==81) {
    const int skillCount=numericCount==81?13:11;
    for(int i=0;i<skillCount;++i) {
      if(v[53+i]<0||v[53+i]>10||v[53+skillCount+i]<0||v[53+skillCount+i]>10) return false;
      s.playerSkills[i]=static_cast<int>(v[53+i]);
      s.enemySkills[i]=static_cast<int>(v[53+skillCount+i]);
    }
  } else if(numericCount==73) {
    for(int i=0;i<10;++i) {
      if(v[53+i]<0||v[53+i]>10||v[63+i]<0||v[63+i]>10) return false;
      const int dst=i<2?i:i+1; // Autofire was added after Shoulder Arms.
      s.playerSkills[dst]=static_cast<int>(v[53+i]);
      s.enemySkills[dst]=static_cast<int>(v[63+i]);
    }
  }
  if(numericCount==77 || numericCount==81) {
    const int flags=numericCount==81?79:75;
    if(v[flags]<0||v[flags]>1||v[flags+1]<0||v[flags+1]>1) return false;
    s.pendingNoActionNextTurn=v[flags]!=0; s.pendingNoMoveNextTurn=v[flags+1]!=0;
  }
  const std::string& encoded=f[numericCount+1];
  for(size_t i=0;i<encoded.size();++i) {
    if(encoded[i]=='%'&&i+2<encoded.size()) {
      const std::string code=encoded.substr(i,3);
      if(code=="%0A") s.log.push_back('\n');
      else if(code=="%0D") s.log.push_back('\r');
      else if(code=="%7C") s.log.push_back('|');
      else if(code=="%25") s.log.push_back('%');
      else s.log.push_back(encoded[i]);
      if(code=="%0A"||code=="%0D"||code=="%7C"||code=="%25") { i+=2; continue; }
    } else s.log.push_back(encoded[i]);
  }
  out=std::move(s); return true;
}
inline bool recoverCampaignSave(const std::string& primary,const std::string& backup,
                                CampaignSave& out,bool* usedBackup=nullptr) {
  CampaignSave candidate;
  if(decodeCampaignSave(primary,candidate)) { out=std::move(candidate); if(usedBackup)*usedBackup=false; return true; }
  if(decodeCampaignSave(backup,candidate)) { out=std::move(candidate); if(usedBackup)*usedBackup=true; return true; }
  return false;
}
} // namespace nightcity
