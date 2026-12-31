#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace nightcity {
struct CampaignSave {
  int version=2;
  int screen=0, role=0, hp=30, armor=7, ammo=8, eddies=120, rep=0;
  int clue=0, turn=0, enemyHp=18, enemyArmor=7, medkits=1;
  bool alarm=false, finished=false;
  int combatRound=1, combatPhase=0;
  int playerMoveRemaining=10, enemyMoveRemaining=10;
  int playerInitiative=0, enemyInitiative=0;
  bool playerActsFirst=true, playerStandardAvailable=true, enemyStandardAvailable=true;
  uint32_t diceState=0xC0FFEEu;
  std::string log;
};

inline uint32_t saveChecksum(const std::string& value) {
  uint32_t hash=2166136261u;
  for (unsigned char c : value) { hash ^= c; hash *= 16777619u; }
  return hash;
}
inline std::string encodeCampaignSave(const CampaignSave& s) {
  char fields[512];
  std::snprintf(fields,sizeof(fields),
    "NCR2|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%u|",
    s.screen,s.role,s.hp,s.armor,s.ammo,s.eddies,s.rep,s.clue,s.turn,
    s.enemyHp,s.enemyArmor,s.medkits,s.alarm?1:0,s.finished?1:0,
    s.combatRound,s.combatPhase,s.playerMoveRemaining,s.enemyMoveRemaining,
    s.playerInitiative,s.enemyInitiative,s.playerActsFirst?1:0,
    s.playerStandardAvailable?1:0,s.enemyStandardAvailable?1:0,
    static_cast<unsigned>(s.diceState));
  std::string payload(fields);
  for (unsigned char ch : s.log) {
    if (ch=='%') payload += "%25";
    else if (ch=='\n') payload += "%0A";
    else if (ch=='\r') payload += "%0D";
    else if (ch=='|') payload += "%7C";
    else payload.push_back(static_cast<char>(ch));
  }
  char suffix[24];
  std::snprintf(suffix,sizeof(suffix),"|%08x",saveChecksum(payload));
  payload += suffix;
  return payload;
}
inline bool decodeCampaignSave(const std::string& data, CampaignSave& out) {
  const size_t marker=data.rfind('|');
  if (marker==std::string::npos || data.size()-marker!=9) return false;
  char* end=nullptr;
  const unsigned long stored=std::strtoul(data.c_str()+marker+1,&end,16);
  if (!end || *end!='\0' || stored!=saveChecksum(data.substr(0,marker))) return false;
  std::vector<std::string> fields;
  size_t start=0;
  while (start<=marker && fields.size()<25) {
    const size_t next=data.find('|',start);
    if (next==std::string::npos || next>marker) { fields.push_back(data.substr(start,marker-start)); break; }
    fields.push_back(data.substr(start,next-start));
    start=next+1;
  }
  if (fields.size()!=25 || fields[0]!="NCR2") return false;
  int v[23]={};
  for (size_t i=0;i<23;++i) {
    char* p=nullptr; const long n=std::strtol(fields[i+1].c_str(),&p,10);
    if (!p || *p!='\0' || n < -1000000 || n > 1000000) return false;
    v[i]=static_cast<int>(n);
  }
  char* diceEnd=nullptr;
  const unsigned long dice=std::strtoul(fields[24].c_str(),&diceEnd,10);
  if (!diceEnd || *diceEnd!='\0' || dice>0xFFFFFFFFul) return false;
  if (v[0]<0 || v[0]>6 || v[2]<-1000 || v[2]>1000 ||
      v[12]<0 || v[12]>1 || v[13]<0 || v[13]>1 ||
      v[14]<1 || v[14]>1000000 || v[15]<0 || v[15]>3 ||
      v[16]<0 || v[16]>1000 || v[17]<0 || v[17]>1000 ||
      v[20]<0 || v[20]>1 || v[21]<0 || v[21]>1 || v[22]<0 || v[22]>1) return false;
  CampaignSave candidate;
  candidate.screen=v[0]; candidate.role=v[1]; candidate.hp=v[2]; candidate.armor=v[3];
  candidate.ammo=v[4]; candidate.eddies=v[5]; candidate.rep=v[6]; candidate.clue=v[7];
  candidate.turn=v[8]; candidate.enemyHp=v[9]; candidate.enemyArmor=v[10]; candidate.medkits=v[11];
  candidate.alarm=v[12]!=0; candidate.finished=v[13]!=0;
  candidate.combatRound=v[14]; candidate.combatPhase=v[15];
  candidate.playerMoveRemaining=v[16]; candidate.enemyMoveRemaining=v[17];
  candidate.playerInitiative=v[18]; candidate.enemyInitiative=v[19];
  candidate.playerActsFirst=v[20]!=0; candidate.playerStandardAvailable=v[21]!=0;
  candidate.enemyStandardAvailable=v[22]!=0; candidate.diceState=static_cast<uint32_t>(dice);
  size_t logStart=0;
  for(int i=0;i<25;++i) { logStart=data.find('|',logStart)+1; if(logStart==0) return false; }
  const std::string encodedLog=data.substr(logStart,marker-logStart);
  for (size_t i=0;i<encodedLog.size();++i) {
    if (encodedLog[i]=='%' && i+2<encodedLog.size()) {
      const std::string code=encodedLog.substr(i,3);
      if (code=="%0A") candidate.log.push_back('\n');
      else if (code=="%0D") candidate.log.push_back('\r');
      else if (code=="%7C") candidate.log.push_back('|');
      else if (code=="%25") candidate.log.push_back('%');
      else candidate.log.push_back(logPart[i]);
      if (code=="%0A" || code=="%0D" || code=="%7C" || code=="%25") { i+=2; continue; }
    } else candidate.log.push_back(encodedLog[i]);
  }
  out=std::move(candidate);
  return true;
}
} // namespace nightcity
