#include "NightCityRedActivity.h"
#include <HalStorage.h>
#include <Memory.h>
#include "../ui/ToyboxFonts.h"
#include "../Shelf.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

std::unique_ptr<Activity> NightCityRedActivity::create(GfxRenderer& r, MappedInputManager& i) {
  return makeUniqueNoThrow<NightCityRedActivity>(r, i);
}
void NightCityRedActivity::onEnter() {
  Activity::onEnter();
  toybox::ensureFonts(renderer);
  if (!loadCampaign()) screen_ = Screen::Intro;
  requestUpdate();
}
void NightCityRedActivity::append(const char* s) {
  if (!log_.empty()) log_ += "\n";
  log_ += s;
  if (log_.size() > 900) log_.erase(0, log_.find('\n') + 1);
  saveCampaign();
}
void NightCityRedActivity::beginCombat() {
  const auto order = nightcity::rollInitiativeOrder(dice_, playerStats_.ref, enemyStats_.ref);
  playerInitiative_ = order.firstIsA ? order.first : order.second;
  enemyInitiative_ = order.firstIsA ? order.second : order.first;
  playerActsFirst_ = order.firstIsA;
  initiativeRolled_ = true;
  const auto playerEffects=nightcity::deriveCriticalInjuryEffects(playerInjuries_);
  const int effectiveMove=nightcity::effectiveMove(playerStats_.move,hp_,30,playerEffects);
  combatRound_ = nightcity::CombatRound(effectiveMove, playerActsFirst_);
  combatRound_.enemy.moveStat=enemyStats_.move;
  combatRound_.enemy.movementRemaining=enemyStats_.move*2;
  screen_ = Screen::Combat;
  char line[96];
  std::snprintf(line, sizeof(line), "Инициатива: ты %d, враг %d. %s ходит первым.",
                playerInitiative_, enemyInitiative_, playerActsFirst_ ? "Ты" : "Враг");
  append(line);
  if (!playerActsFirst_) enemyTurn();
}
void NightCityRedActivity::choose(int row) {
  switch (screen_) {
    case Screen::Intro:
      screen_ = Screen::Role; break;
    case Screen::Role:
      role_ = row;
      screen_ = Screen::Briefing;
      append("Контракт: вернуть похищенный чип из склада «Тигров».");
      break;
    case Screen::Briefing:
      screen_ = Screen::Choice; break;
    case Screen::Choice:
      if (row == 0) {
        const auto check=nightcity::skillCheck(dice_,playerStats_,playerSkills_,nightcity::SkillId::Stealth,15);
        char b[112]; std::snprintf(b,sizeof(b),"Скрытность: D10 %d + DEX %d + навык %d = %d / СЛ 15.",
          check.die,playerStats_.dex,playerSkills_.stealth,check.total); append(b);
        if (check.success) { clue_++; eddies_ += 40; append("Успех: найден служебный вход, +40 эдди."); }
        else { alarm_ = true; hp_ -= 4; append("Провал: тревога, получено 4 урона."); }
        beginCombat();
      } else if (row == 1) {
        eddies_ -= 30; ammo_--; enemyHp_ -= 8; alarm_ = true;
        append("Подкуп охранника провалился; началась перестрелка.");
        beginCombat();
      } else {
        clue_++; append("Ты изучил терминал: найден код доступа."); beginCombat();
      }
      break;
    case Screen::Combat: {
      if (row == 0) {
        const int metres = combatRound_.player.movementRemaining;
        if (metres > 0 && combatRound_.playerMoveMetres(metres)) {
          const auto effects=nightcity::deriveCriticalInjuryEffects(playerInjuries_);
          const int recurring=nightcity::applyFootMovementInjuryDamage(hp_,effects,metres);
          append(recurring>0?"Травма после движения: получено 5 прямого урона HP.":"Перемещение: использован доступный запас MOVE.");
        }
        else append("Очки перемещения закончились.");
      } else if (row == 1) {
        if (combatRound_.playerRun()) append("Бег: стандартное действие потрачено, +MOVE x 2 м.");
        else append("Для бега нужны доступное стандартное действие и корректный ход.");
      } else if (row == 2) {
        const auto injuryEffects=nightcity::deriveCriticalInjuryEffects(playerInjuries_);
        if(injuryEffects.armDisabled || injuryEffects.handDisabled) { append("Нельзя стрелять: травма руки или кисти."); break; }
        if (ammo_ <= 0) { append("Нет патронов: выбери перезарядку."); break; }
        if (!combatRound_.playerStandardAction()) { append("Стандартное действие уже потрачено."); break; }
        --ammo_;
        nightcity::Combatant target;
        target.hp = enemyHp_; target.maxHp = 18; target.armorSp = enemyArmor_;
        const auto shot = nightcity::resolveRangedAttack(
            dice_, nightcity::Weapon::AssaultRifle, nightcity::Range::R13_25,
            playerStats_.ref, nightcity::skillRank(playerSkills_,nightcity::SkillId::ShoulderArms), target, enemyStats_.ref, enemyStats_.dex, nightcity::skillRank(enemySkills_,nightcity::SkillId::Evasion), false,
            -nightcity::effectiveActionPenalty(hp_,30,nightcity::deriveCriticalInjuryEffects(playerInjuries_))
            -nightcity::deriveCriticalInjuryEffects(playerInjuries_).rangedVisionPenalty);
        char detail[112];
        if (!shot.hit) {
          std::snprintf(detail, sizeof(detail), "Выстрел: %d против СЛ %d — промах.", shot.attackRoll, shot.dv);
          append(detail);
        } else {
          enemyHp_ = target.hp; enemyArmor_ = target.armorSp;
          std::snprintf(detail, sizeof(detail), "Попадание: %d; урон %d; ОС врага %d.",
                        shot.attackRoll, shot.applied.hpDamage, enemyArmor_);
          append(detail);
          if (shot.damage.critical) {
            const auto injury = nightcity::rollCriticalInjury(dice_);
            nightcity::recordCriticalInjury(target, enemyInjuries_, false, injury.total);
            enemyDeathSavePenalty_=target.deathSavePenalty;
            enemyHp_ = target.hp;
            std::snprintf(detail, sizeof(detail), "Критическая травма: %s (%d).",
                          nightcity::criticalInjuryName(false, injury.total), injury.total);
            append(detail);
          }
        }
        checkCombatEnd();
      } else if (row == 3) {
        if (!combatRound_.playerStandardAction()) { append("Стандартное действие уже потрачено."); break; }
        if (clue_ > 0) { enemyHp_ -= 5; append("Использован код/улика: враг дезориентирован."); }
        else { append("Ты занял укрытие: тактическое действие выполнено."); }
        checkCombatEnd();
      } else if (row == 4) {
        if (medkits_ <= 0) { append("Аптечек нет."); break; }
        if (!combatRound_.playerStandardAction()) { append("Стандартное действие уже потрачено."); break; }
        --medkits_; hp_ += 8; if (hp_ > 30) hp_ = 30; append("Аптечка: +8 HP.");
      } else if (row == 5) {
        const auto injuryEffects=nightcity::deriveCriticalInjuryEffects(playerInjuries_);
        if(injuryEffects.handDisabled) { append("Нельзя перезарядить оружие: кисть выведена из строя."); break; }
        if (!combatRound_.playerStandardAction()) { append("Стандартное действие уже потрачено."); break; }
        ammo_ = 8; append("Перезарядка: магазин заполнен.");
      } else if (row == 6) {
        finishPlayerTurn();
      } else if (row == 7) {
        if (!combatRound_.playerStandardAction()) { append("Стандартное действие уже потрачено."); break; }
        nightcity::Combatant patient;
        patient.hp=hp_; patient.maxHp=30; patient.armorSp=armor_;
        patient.baseDeathSavePenalty=playerInjuries_.deathSavePenalty;
        patient.deathSavePenalty=playerDeathSavePenalty_; patient.dead=playerDead_;
        if(hp_<=0) {
          bool success=false, attempted=false;
          const nightcity::SkillId ids[]={nightcity::SkillId::Paramedic,nightcity::SkillId::FirstAid};
          const nightcity::MedicalSkill med[]={nightcity::MedicalSkill::Paramedic,nightcity::MedicalSkill::FirstAid};
          for(int i=0;i<2&&!success;++i) {
            if(nightcity::skillRank(playerSkills_,ids[i])<=0) continue;
            attempted=true; const int dv=nightcity::stabilizationDv(med[i]);
            const auto check=nightcity::skillCheck(dice_,playerStats_,playerSkills_,ids[i],dv);
            if(nightcity::stabilizePatient(patient,playerInjuries_,med[i],check.total)) {
              hp_=patient.hp; playerDeathSavePenalty_=patient.deathSavePenalty;
              append("Стабилизация успешна: персонаж выведен из смертельного состояния с 1 HP."); success=true;
            }
          }
          if(!success) append(attempted?"Стабилизация не удалась: проверка не достигла СЛ.":"Нет навыка First Aid или Paramedic для стабилизации.");
        } else {
          bool treated=false;
          const nightcity::MedicalSkill med[]={nightcity::MedicalSkill::Paramedic,nightcity::MedicalSkill::Paramedic,nightcity::MedicalSkill::Surgery,nightcity::MedicalSkill::FirstAid};
          const nightcity::SkillId ids[]={nightcity::SkillId::Paramedic,nightcity::SkillId::Paramedic,nightcity::SkillId::Surgery,nightcity::SkillId::FirstAid};
          const bool quick[]={true,false,false,true};
          for(int i=0;i<4&&!treated;++i) {
            if(nightcity::skillRank(playerSkills_,ids[i])<=0) continue;
            for(int head=0;head<2&&!treated;++head) {
              const uint16_t mask=head?playerInjuries_.headMask:playerInjuries_.bodyMask;
              for(int roll=2;roll<=12&&!treated;++roll) {
                if((mask&(1u<<(roll-2)))==0) continue;
                const int dv=quick[i]?nightcity::injuryQuickFixDv(head!=0,roll,med[i]):nightcity::injuryTreatmentDv(head!=0,roll,med[i]);
                if(dv<0) continue;
                const bool deathPenaltyInjury=nightcity::criticalInjuryRaisesDeathSavePenalty(head!=0,roll);
                if(quick[i] && (head?(roll!=5&&roll!=7):(roll!=7&&roll!=9))) continue;
                const auto check=nightcity::skillCheck(dice_,playerStats_,playerSkills_,ids[i],dv);
                if(nightcity::treatCriticalInjury(playerInjuries_,head!=0,roll,med[i],check.total,quick[i])) {
                  if(deathPenaltyInjury && playerDeathSavePenalty_>0) --playerDeathSavePenalty_;
                  char line[128]; std::snprintf(line,sizeof(line),"Лечение: %s устранена, результат %d / СЛ %d.",
                    nightcity::criticalInjuryName(head!=0,roll),check.total,dv); append(line); treated=true;
                } else {
                  char line[96]; std::snprintf(line,sizeof(line),"Лечение не удалось: %d / СЛ %d.",check.total,dv); append(line); treated=true;
                }
              }
            }
          }
          if(!treated) append("Нет подходящей травмы или медицинского навыка для лечения.");
        }
            } else {
        screen_ = Screen::Log;
      }
      break;
    }
    case Screen::Result:
      hp_ = 30; armor_ = 7; ammo_ = 8; enemyHp_ = 18; enemyArmor_ = 7; medkits_ = 1; alarm_ = false; clue_ = 0; turn_++;
      screen_ = Screen::Intro; break;
    case Screen::Log:
      screen_ = Screen::Combat; break;
  }
  saveCampaign();
  requestUpdate();
}


void NightCityRedActivity::checkCombatEnd() {
  if (!playerDead_ && enemyHp_ > 0) return;
  finished_ = enemyHp_ <= 0 && !playerDead_;
  if (finished_) { eddies_ += 180; rep_++; append("Контракт выполнен: +180 эдди, репутация +1."); }
  else append("Контракт сорван. Нужна другая тактика.");
  screen_ = Screen::Result;
}
void NightCityRedActivity::enemyTurn() {
  if (screen_ != Screen::Combat || combatRound_.phase != nightcity::CombatPhase::EnemyTurn) return;
  combatRound_.enemyMoveMetres(combatRound_.enemy.movementRemaining);
  if (enemyHp_ > 0 && combatRound_.enemyStandardAction()) {
    nightcity::Combatant player;
    player.hp=hp_; player.maxHp=30; player.armorSp=armor_;
    player.baseDeathSavePenalty=playerInjuries_.deathSavePenalty;
    player.deathSavePenalty=playerDeathSavePenalty_; player.dead=playerDead_;
    const auto injuryEffects=nightcity::deriveCriticalInjuryEffects(playerInjuries_);
    const bool mayDodge=playerStats_.ref>=8 && nightcity::canDodgeWithInjuries(injuryEffects);
    const auto incoming=nightcity::resolveRangedAttack(
        dice_,nightcity::Weapon::Pistol,nightcity::Range::R13_25,
        enemyStats_.ref,nightcity::skillRank(enemySkills_,nightcity::SkillId::Handgun),
        player,playerStats_.ref,playerStats_.dex,
        nightcity::skillRank(playerSkills_,nightcity::SkillId::Evasion),mayDodge);
    hp_=player.hp; armor_=player.armorSp;
    playerDeathSavePenalty_=player.deathSavePenalty; playerDead_=player.dead;
    char line[128];
    if(!incoming.hit) {
      std::snprintf(line,sizeof(line),"Противник промахнулся: атака %d, защита/СЛ %d.",
                    incoming.attackRoll,mayDodge?incoming.defenderRoll:incoming.dv);
      append(line);
    } else {
      std::snprintf(line,sizeof(line),
        "Противник попал: атака %d, урон %d HP, ОС %d.",
        incoming.attackRoll,incoming.applied.hpDamage,armor_);
      append(line);
    }
    if(incoming.hit && incoming.damage.critical) {
      const auto injury=nightcity::rollCriticalInjury(dice_);
      nightcity::recordCriticalInjury(player,playerInjuries_,false,injury.total);
      // These restrictions apply on the turn immediately following the injury,
      // not again on every later turn merely because the injury remains.
      if(injury.total==10) pendingNoActionNextTurn_=true;
      playerDeathSavePenalty_=player.deathSavePenalty;
      std::snprintf(line,sizeof(line),"Критическая травма тела: %s (%d).",
                    nightcity::criticalInjuryName(false,injury.total),injury.total);
      append(line);
    }
  }
  const bool over = playerDead_ || enemyHp_ <= 0;
  combatRound_.finishEnemyTurn(over);
  if(screen_==Screen::Combat && combatRound_.phase==nightcity::CombatPhase::PlayerTurn) {
    if(pendingNoActionNextTurn_) { combatRound_.player.standardAvailable=false; pendingNoActionNextTurn_=false; append("Травма позвоночника: стандартное действие недоступно в этом ходу."); }
    if(pendingNoMoveNextTurn_) { combatRound_.player.movementRemaining=0; pendingNoMoveNextTurn_=false; append("Травма уха: перемещение недоступно в этом ходу."); }
    const auto effects=nightcity::deriveCriticalInjuryEffects(playerInjuries_);
    combatRound_.player.moveStat=nightcity::effectiveMove(playerStats_.move,hp_,30,effects);
    combatRound_.player.movementRemaining=std::min(combatRound_.player.movementRemaining,
                                                   combatRound_.player.moveStat*2);
  }
  if(screen_==Screen::Combat && combatRound_.phase==nightcity::CombatPhase::PlayerTurn && hp_<=0 && !playerDead_) {
    nightcity::Combatant dying;
    dying.hp=hp_; dying.dead=playerDead_; dying.deathSavePenalty=playerDeathSavePenalty_;
    const bool survived=nightcity::deathSave(dice_,playerStats_.body,dying);
    playerDeathSavePenalty_=dying.deathSavePenalty; playerDead_=dying.dead;
    char deathLine[96];
    std::snprintf(deathLine,sizeof(deathLine),"Спасбросок BODY %d: %s, штраф %d.",
      playerStats_.body,survived?"выжил":"провален",playerDeathSavePenalty_);
    append(deathLine);
  }
  checkCombatEnd();
}
void NightCityRedActivity::finishPlayerTurn() {
  if (screen_ != Screen::Combat || combatRound_.phase != nightcity::CombatPhase::PlayerTurn) return;
  checkCombatEnd();
  if (screen_ != Screen::Combat) return;
  if (combatRound_.finishPlayerTurn()) enemyTurn();
}

void NightCityRedActivity::saveCampaign() {
  nightcity::CampaignSave state;
  state.screen=static_cast<int>(screen_); state.role=role_; state.hp=hp_;
  state.armor=armor_; state.ammo=ammo_; state.eddies=eddies_; state.rep=rep_;
  state.clue=clue_; state.turn=turn_; state.enemyHp=enemyHp_; state.enemyArmor=enemyArmor_;
  state.medkits=medkits_; state.alarm=alarm_; state.finished=finished_; state.log=log_;
  state.combatRound=combatRound_.round; state.combatPhase=static_cast<int>(combatRound_.phase);
  state.playerMoveRemaining=combatRound_.player.movementRemaining;
  state.enemyMoveRemaining=combatRound_.enemy.movementRemaining;
  state.playerInitiative=playerInitiative_; state.enemyInitiative=enemyInitiative_;
  state.playerActsFirst=playerActsFirst_;
  state.playerStandardAvailable=combatRound_.player.standardAvailable;
  state.enemyStandardAvailable=combatRound_.enemy.standardAvailable;
  state.diceState=dice_.state;
  state.playerDeathSavePenalty=playerDeathSavePenalty_;
  state.playerBaseDeathSavePenalty=playerInjuries_.deathSavePenalty;
  state.enemyDeathSavePenalty=enemyDeathSavePenalty_;
  state.playerDead=playerDead_; state.enemyDead=enemyDead_;
  state.pendingNoActionNextTurn=pendingNoActionNextTurn_;
  state.pendingNoMoveNextTurn=pendingNoMoveNextTurn_;
  state.playerBodyInjuries=playerInjuries_.bodyMask; state.playerHeadInjuries=playerInjuries_.headMask;
  state.enemyBodyInjuries=enemyInjuries_.bodyMask; state.enemyHeadInjuries=enemyInjuries_.headMask;
  const int ps[10]={playerStats_.intStat,playerStats_.ref,playerStats_.dex,playerStats_.tech,playerStats_.cool,playerStats_.will,playerStats_.luck,playerStats_.move,playerStats_.body,playerStats_.emp};
  const int es[10]={enemyStats_.intStat,enemyStats_.ref,enemyStats_.dex,enemyStats_.tech,enemyStats_.cool,enemyStats_.will,enemyStats_.luck,enemyStats_.move,enemyStats_.body,enemyStats_.emp};
  for(int i=0;i<10;++i) { state.playerStats[i]=ps[i]; state.enemyStats[i]=es[i]; }
  const int pskills[13]={playerSkills_.handgun,playerSkills_.shoulderArms,playerSkills_.autofire,playerSkills_.brawling,playerSkills_.melee,playerSkills_.evasion,playerSkills_.athletics,playerSkills_.stealth,playerSkills_.perception,playerSkills_.concentration,playerSkills_.firstAid,playerSkills_.paramedic,playerSkills_.surgery};
  const int eskills[13]={enemySkills_.handgun,enemySkills_.shoulderArms,enemySkills_.autofire,enemySkills_.brawling,enemySkills_.melee,enemySkills_.evasion,enemySkills_.athletics,enemySkills_.stealth,enemySkills_.perception,enemySkills_.concentration,enemySkills_.firstAid,enemySkills_.paramedic,enemySkills_.surgery};
  for(int i=0;i<13;++i) { state.playerSkills[i]=pskills[i]; state.enemySkills[i]=eskills[i]; }
  const std::string encoded=nightcity::encodeCampaignSave(state);
  Storage.ensureDirectoryExists("/.crosspoint");
  const String previous=Storage.readFile("/.crosspoint/nightcityred.sav");
  nightcity::CampaignSave verifiedPrevious;
  if(previous.length()>0 &&
     nightcity::decodeCampaignSave(std::string(previous.c_str(),previous.length()),verifiedPrevious))
    Storage.writeFile("/.crosspoint/nightcityred.bak",previous);
  Storage.writeFile("/.crosspoint/nightcityred.sav", String(encoded.c_str()));
}
bool NightCityRedActivity::loadCampaign() {
  const String raw=Storage.readFile("/.crosspoint/nightcityred.sav");
  const String backup=Storage.readFile("/.crosspoint/nightcityred.bak");
  nightcity::CampaignSave state;
  if (!nightcity::recoverCampaignSave(std::string(raw.c_str(),raw.length()),
      std::string(backup.c_str(),backup.length()),state)) return false;
  screen_=static_cast<Screen>(state.screen); role_=state.role; hp_=state.hp;
  armor_=state.armor; ammo_=state.ammo; eddies_=state.eddies; rep_=state.rep;
  clue_=state.clue; turn_=state.turn; enemyHp_=state.enemyHp; enemyArmor_=state.enemyArmor;
  medkits_=state.medkits; alarm_=state.alarm; finished_=state.finished; log_=state.log;
  playerInitiative_=state.playerInitiative; enemyInitiative_=state.enemyInitiative;
  playerActsFirst_=state.playerActsFirst; initiativeRolled_=screen_==Screen::Combat;
  combatRound_=nightcity::CombatRound(playerStats_.move,playerActsFirst_);
  combatRound_.enemy.moveStat=enemyStats_.move;
  combatRound_.round=state.combatRound;
  combatRound_.phase=static_cast<nightcity::CombatPhase>(state.combatPhase);
  combatRound_.player.movementRemaining=state.playerMoveRemaining;
  combatRound_.enemy.movementRemaining=state.enemyMoveRemaining;
  combatRound_.player.standardAvailable=state.playerStandardAvailable;
  combatRound_.enemy.standardAvailable=state.enemyStandardAvailable;
  dice_.state=state.diceState;
  playerDeathSavePenalty_=state.playerDeathSavePenalty;
  playerInjuries_.deathSavePenalty=state.playerBaseDeathSavePenalty;
  enemyDeathSavePenalty_=state.enemyDeathSavePenalty;
  playerDead_=state.playerDead; enemyDead_=state.enemyDead;
  pendingNoActionNextTurn_=state.pendingNoActionNextTurn;
  pendingNoMoveNextTurn_=state.pendingNoMoveNextTurn;
  playerInjuries_.bodyMask=state.playerBodyInjuries; playerInjuries_.headMask=state.playerHeadInjuries;
  enemyInjuries_.bodyMask=state.enemyBodyInjuries; enemyInjuries_.headMask=state.enemyHeadInjuries;
  playerStats_=nightcity::CharacterStats{state.playerStats[0],state.playerStats[1],state.playerStats[2],state.playerStats[3],state.playerStats[4],state.playerStats[5],state.playerStats[6],state.playerStats[7],state.playerStats[8],state.playerStats[9]};
  enemyStats_=nightcity::CharacterStats{state.enemyStats[0],state.enemyStats[1],state.enemyStats[2],state.enemyStats[3],state.enemyStats[4],state.enemyStats[5],state.enemyStats[6],state.enemyStats[7],state.enemyStats[8],state.enemyStats[9]};
   playerSkills_=nightcity::SkillRanks{state.playerSkills[0],state.playerSkills[1],state.playerSkills[2],state.playerSkills[3],state.playerSkills[4],state.playerSkills[5],state.playerSkills[6],state.playerSkills[7],state.playerSkills[8],state.playerSkills[9],state.playerSkills[10],state.playerSkills[11],state.playerSkills[12]};
   enemySkills_=nightcity::SkillRanks{state.enemySkills[0],state.enemySkills[1],state.enemySkills[2],state.enemySkills[3],state.enemySkills[4],state.enemySkills[5],state.enemySkills[6],state.enemySkills[7],state.enemySkills[8],state.enemySkills[9],state.enemySkills[10],state.enemySkills[11],state.enemySkills[12]};
  const auto loadedEffects=nightcity::deriveCriticalInjuryEffects(playerInjuries_);
  combatRound_.player.moveStat=nightcity::effectiveMove(playerStats_.move,hp_,30,loadedEffects);
  combatRound_.player.movementRemaining=std::min(combatRound_.player.movementRemaining,
                                                 combatRound_.player.moveStat*2);
  return true;
}

void NightCityRedActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    shelf::leave(renderer, mappedInput);
    return;
  }
  int x = 0, y = 0;
  if (!mappedInput.wasScreenTapped(x, y)) return;

  // Hit regions follow the actual labels on the 480x800 portrait screen.
  // Do not interpret the header as a global "reset" button.
  switch (screen_) {
    case Screen::Intro:
    case Screen::Briefing:
    case Screen::Result:
    case Screen::Log:
      choose(0);
      return;
    case Screen::Role:
      if (y >= 220 && y < 275) choose(0);
      else if (y >= 275 && y < 330) choose(1);
      else if (y >= 330 && y < 385) choose(2);
      else if (y >= 385 && y < 440) choose(3);
      else if (y >= 440 && y < 500) choose(4);
      return;
    case Screen::Choice:
      if (y >= 185 && y < 250) choose(0);
      else if (y >= 250 && y < 320) choose(1);
      else if (y >= 320 && y < 390) choose(2);
      return;
    case Screen::Combat:
      if (y >= 255 && y < 300) choose(0);
      else if (y >= 300 && y < 345) choose(1);
      else if (y >= 345 && y < 390) choose(2);
      else if (y >= 390 && y < 435) choose(3);
      else if (y >= 435 && y < 480) choose(4);
      else if (y >= 480 && y < 525) choose(5);
      else if (y >= 525 && y < 570) choose(6);
      else if (y >= 570 && y < 615) choose(7);
      else if (y >= 615 && y < 660) choose(8);
      return;
  }
}
void NightCityRedActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const int w = renderer.getScreenWidth();
  renderer.fillRect(0, 0, w, 62, true);
  renderer.drawText(toybox::kDisplayFontId, 16, 18, "NIGHT CITY RED", false);
  renderer.drawText(toybox::kUiFontId, 14, 78, "НОЧНОЙ КОНТРАКТ", true);
  char stats[128];
  std::snprintf(stats, sizeof(stats), "HP %d  БРОНЯ %d  ПАТРОНЫ %d", hp_, armor_, ammo_);
  renderer.drawText(toybox::kUiFontId, 14, 112, stats, true);
  std::snprintf(stats, sizeof(stats), "ЭДДИ %d  АПТЕЧКИ %d  РЕП %d", eddies_, medkits_, rep_);
  renderer.drawText(toybox::kUiFontId, 14, 140, stats, true);
  const char* lines[4] = {"Продолжить / выбрать", "Нажми нужную область экрана", "Журнал событий", "Назад"};
  switch (screen_) {
    case Screen::Intro:
      renderer.drawText(toybox::kUiFontId, 14, 205, "Найт-Сити, 2077. Дождь смывает следы.", true);
      renderer.drawText(toybox::kUiFontId, 14, 245, "Тебе предлагают опасный контракт.", true);
      renderer.drawText(toybox::kUiFontId, 14, 315, "КОСНИСЬ ЭКРАНА, ЧТОБЫ НАЧАТЬ", true); break;
    case Screen::Role:
      renderer.drawText(toybox::kUiFontId, 14, 195, "ВЫБЕРИ РОЛЬ (касание строки)", true);
      renderer.drawText(toybox::kUiFontId, 24, 245, "SOLO — боец", true);
      renderer.drawText(toybox::kUiFontId, 24, 300, "NETRUNNER — взлом", true);
      renderer.drawText(toybox::kUiFontId, 24, 355, "TECH — техника", true);
      renderer.drawText(toybox::kUiFontId, 24, 410, "MEDTECH — лечение", true);
      renderer.drawText(toybox::kUiFontId, 24, 465, "FIXER — связи", true); break;
    case Screen::Briefing:
      renderer.drawText(toybox::kUiFontId, 14, 205, "ЦЕЛЬ: вернуть украденный чип.", true);
      renderer.drawText(toybox::kUiFontId, 14, 250, "Склад охраняется бандой «Тигры».", true);
      renderer.drawText(toybox::kUiFontId, 14, 310, "КОСНИСЬ ДЛЯ ВЫБОРА ПОДХОДА", true); break;
    case Screen::Choice:
      renderer.drawText(toybox::kUiFontId, 14, 205, "1. Пробраться скрытно (D10)", true);
      renderer.drawText(toybox::kUiFontId, 14, 275, "2. Подкупить охрану (30 эдди)", true);
      renderer.drawText(toybox::kUiFontId, 14, 345, "3. Взломать терминал", true); break;
    case Screen::Combat:
      std::snprintf(stats, sizeof(stats), "ВРАГ: %d HP  ТРЕВОГА: %s", enemyHp_, alarm_ ? "ДА" : "НЕТ");
      renderer.drawText(toybox::kUiFontId, 14, 190, stats, true);
      std::snprintf(stats, sizeof(stats), "РАУНД %d | ИНИЦ. %d/%d", combatRound_.round, playerInitiative_, enemyInitiative_);
      renderer.drawText(toybox::kUiFontId, 14, 215, stats, true);
      std::snprintf(stats, sizeof(stats), "ДВИЖ. %d м | ДЕЙСТВИЕ %s",
                    combatRound_.player.movementRemaining,
                    combatRound_.player.standardAvailable ? "ЕСТЬ" : "ПОТРАЧЕНО");
      renderer.drawText(toybox::kUiFontId, 14, 240, stats, true);
      renderer.drawText(toybox::kUiFontId, 14, 275, "1. Перемещение (MOVE x 2)", true);
      renderer.drawText(toybox::kUiFontId, 14, 320, "2. Бег (MOVE x 2)", true);
      renderer.drawText(toybox::kUiFontId, 14, 365, "3. Выстрел из автомата", true);
      renderer.drawText(toybox::kUiFontId, 14, 410, "4. Тактика / использовать улику", true);
      renderer.drawText(toybox::kUiFontId, 14, 455, "5. Использовать аптечку", true);
      renderer.drawText(toybox::kUiFontId, 14, 500, "6. Перезарядить оружие", true);
      renderer.drawText(toybox::kUiFontId, 14, 545, "7. Завершить ход", true);
      renderer.drawText(toybox::kUiFontId, 14, 590, "8. Первая помощь (лечение травмы)", true);
      renderer.drawText(toybox::kUiFontId, 14, 635, "9. Журнал событий", true); break;
    case Screen::Result:
      renderer.drawText(toybox::kUiFontId, 14, 220, finished_ ? "КОНТРАКТ ВЫПОЛНЕН" : "КОНТРАКТ ПРОВАЛЕН", true);
      renderer.drawText(toybox::kUiFontId, 14, 275, "Коснись экрана для новой попытки.", true); break;
    case Screen::Log:
      renderer.drawText(toybox::kUiFontId, 14, 195, "ЖУРНАЛ (касание возвращает в бой)", true);
      renderer.drawText(toybox::kUiFontId, 14, 245, log_.c_str(), true); break;
  }
  renderer.drawRect(8, 670, w - 16, 100, true);
  renderer.drawText(toybox::kUiFontId, 18, 690, lines[0], true);
  renderer.drawText(toybox::kUiFontId, 18, 730, lines[1], true);
  renderer.displayBuffer();
}
