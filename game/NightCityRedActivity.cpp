#include "NightCityRedActivity.h"
#include <HalStorage.h>
#include <Memory.h>
#include "../ui/ToyboxFonts.h"
#include "../Shelf.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../../fontIds.h"

static const char* localizedCriticalInjuryName(bool head,int total,bool russian) {
  static const char* bodyEn[11]={"Dismembered arm","Dismembered hand","Collapsed lung","Broken ribs","Broken arm","Foreign object","Broken leg","Torn muscle","Spinal injury","Crushed fingers","Dismembered leg"};
  static const char* headEn[11]={"Lost eye","Brain injury","Damaged eye","Concussion","Broken jaw","Foreign object","Whiplash","Cracked skull","Damaged ear","Crushed windpipe","Lost ear"};
  if(total<2||total>12) return russian?"Некорректный результат":"Invalid result";
  return russian?nightcity::criticalInjuryName(head,total):(head?headEn[total-2]:bodyEn[total-2]);
}

std::unique_ptr<Activity> NightCityRedActivity::create(GfxRenderer& r, MappedInputManager& i) {
  return makeUniqueNoThrow<NightCityRedActivity>(r, i);
}
void NightCityRedActivity::onEnter() {
  Activity::onEnter();
  toybox::ensureFonts(renderer);
  loadSettings();
  if (loadCampaign()) screen_ = Screen::Menu;
  else { screen_ = Screen::Menu; resumeScreen_ = Screen::Intro; }
  requestUpdate();
}
void NightCityRedActivity::loadSettings() {
  const String raw=Storage.readFile("/.crosspoint/nightcityred.lang");
  language_ = raw.length()>0 && raw[0]=='0' ? 0 : 1;
  fontSize_ = raw.length()>1 ? raw[1]-'0' : 1;
  if(fontSize_<0 || fontSize_>2) fontSize_=1;
}
void NightCityRedActivity::saveSettings() {
  Storage.ensureDirectoryExists("/.crosspoint");
  char settings[3]={static_cast<char>(language_==1?'1':'0'),static_cast<char>('0'+fontSize_),0};
  Storage.writeFile("/.crosspoint/nightcityred.lang",String(settings));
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
  append(language_ ? "Ты входишь на склад. Между контейнерами мигают аварийные лампы; впереди — вооружённый охранник." :
                     "You enter the warehouse. Warning lights pulse between containers; an armed guard blocks the way.");
  append(alarm_ ? (language_ ? "Поднята тревога: противник уже заметил тебя и готовится открыть огонь." :
                               "The alarm is active: the guard has spotted you and is preparing to fire.") :
                  (language_ ? "Пока охранник не уверен, где ты. У тебя есть мгновение занять позицию." :
                               "The guard has not fully located you. You have a moment to take position."));
  char line[112];
  std::snprintf(line, sizeof(line), language_ ? "Инициатива: ты %d, враг %d. %s ходит первым." :
                                            "Initiative: you %d, enemy %d. %s acts first.",
                playerInitiative_, enemyInitiative_, playerActsFirst_ ? (language_?"Ты":"You") : (language_?"Враг":"Enemy"));
  append(line);
  if (!playerActsFirst_) enemyTurn();
}
void NightCityRedActivity::choose(int row) {
  switch (screen_) {
    case Screen::Menu:
      if (row == 0) {
        hp_=30; armor_=7; ammo_=8; eddies_=120; rep_=0; clue_=0; turn_=0;
        enemyHp_=18; enemyArmor_=7; medkits_=1; alarm_=false; finished_=false;
        playerInjuries_={}; enemyInjuries_={}; playerDeathSavePenalty_=0;
        enemyDeathSavePenalty_=0; playerDead_=false; enemyDead_=false;
        pendingNoActionNextTurn_=false; pendingNoMoveNextTurn_=false;
        log_.clear(); dice_.state=0xC0FFEEu; role_=0;
        resumeScreen_=Screen::Intro; screen_=Screen::Intro;
        append(language_?"Новая кампания началась.":"New campaign started.");
      } else if (row == 1) {
        screen_=resumeScreen_;
      } else if (row == 2) {
        screen_=Screen::Character;
      } else if (row == 3) {
        saveCampaign(); append(language_?"Кампания сохранена.":"Campaign saved.");
        screen_=Screen::Menu;
      } else if (row == 4) {
        if (loadCampaign()) screen_=resumeScreen_;
        else append(language_?"Нет сохранения.":"No valid save found.");
      } else if (row == 5) screen_=Screen::Settings;
      else if (row == 6) { rulesPage_=0; screen_=Screen::Rules; }
      break;
    case Screen::Character:
      if (row == 0) screen_ = Screen::Menu;
      else characterPage_ = 1 - characterPage_;
      break;
    case Screen::Settings:
      if(row==0) { language_=1-language_; saveSettings(); }
      else if(row==1) { fontSize_=(fontSize_+1)%3; saveSettings(); }
      else screen_=Screen::Menu;
      break;
    case Screen::Rules:
      if(row==0) rulesPage_=(rulesPage_+1)%4;
      else if(row==1) rulesPage_=(rulesPage_+3)%4;
      else screen_=Screen::Menu;
      break;
    case Screen::Info:
      screen_=infoReturnScreen_;
      break;
    case Screen::Intro:
      screen_ = Screen::Role; break;
    case Screen::Role:
      role_ = row;
      screen_ = Screen::Briefing;
      append(language_?"Контракт: вернуть украденный чип со склада банды «Тигриные когти».":"Contract: recover the stolen chip from the Tiger Claws warehouse.");
      break;
    case Screen::Briefing:
      screen_ = Screen::Choice; break;
    case Screen::Choice:
      if (row == 0) {
        const auto check=nightcity::skillCheck(dice_,playerStats_,playerSkills_,nightcity::SkillId::Stealth,15);
        char b[112];
        if(language_) std::snprintf(b,sizeof(b),"Скрытность: 1к10 %d + ЛОВ %d + навык %d = %d / СЛ 15.",check.die,playerStats_.dex,playerSkills_.stealth,check.total);
        else std::snprintf(b,sizeof(b),"Stealth: D10 %d + DEX %d + skill %d = %d / DV 15.",check.die,playerStats_.dex,playerSkills_.stealth,check.total);
        append(b);
        if (check.success) { clue_++; eddies_ += 40; append(language_?"Успех: найден служебный вход, получено 40 эдди.":"Success: service entrance found, +40 eddies."); }
        else { alarm_ = true; hp_ -= 4; append(language_?"Провал: поднята тревога, получено 4 урона.":"Failure: alarm raised, took 4 damage."); }
        beginCombat();
      } else if (row == 1) {
        eddies_ -= 30; ammo_--; enemyHp_ -= 8; alarm_ = true;
        append(language_?"Подкуп провалился. Началась перестрелка.":"Bribe failed; firefight started.");
        beginCombat();
      } else {
        clue_++; append(language_?"Ты проверил терминал и нашёл код доступа.":"You searched the terminal: access code found."); beginCombat();
      }
      break;
    case Screen::Combat: {
      if (row == 0) {
        const int metres = combatRound_.player.movementRemaining;
        if (metres > 0 && combatRound_.playerMoveMetres(metres)) {
          const auto effects=nightcity::deriveCriticalInjuryEffects(playerInjuries_);
          const int recurring=nightcity::applyFootMovementInjuryDamage(hp_,effects,metres);
          char moveLine[112];
          std::snprintf(moveLine,sizeof(moveLine),language_?"Ты проходишь %d м между ящиками и бетонными опорами.":"You move %d m between crates and concrete supports.",metres);
          append(moveLine);
          append(recurring>0?(language_?"Травма ноги даёт о себе знать: потеряно 5 ПЗ.":"Your leg injury flares up: lose 5 HP."):(language_?"Ты занял новую позицию. Перемещение на этот ход исчерпано.":"You reach a new position. Movement is spent for this turn."));
        }
        else append(language_?"Ты уже использовал всё доступное перемещение.":"No movement remaining this turn.");
      } else if (row == 1) {
        if (combatRound_.playerRun()) {
          append(language_?"Ты срываешься с места и перебегаешь к следующему укрытию. Обычное действие потрачено; доступно ещё одно перемещение.":"You sprint for the next piece of cover. Your standard action is spent; a second move is available.");
        } else append(language_?"Для бега нужно сначала начать движение и сохранить обычное действие.":"To run, start moving first and keep your standard action available.");
      } else if (row == 2) {
        const auto injuryEffects=nightcity::deriveCriticalInjuryEffects(playerInjuries_);
        if(injuryEffects.armDisabled || injuryEffects.handDisabled) { append(language_?"Нельзя стрелять: рука или кисть не действует.":"Cannot shoot: arm or hand is unusable."); break; }
        if (ammo_ <= 0) { append(language_?"Патроны закончились. Нужно перезарядить оружие.":"Out of ammo: reload."); break; }
        if (!combatRound_.playerStandardAction()) { append(language_?"Обычное действие уже потрачено.":"Standard action already used."); break; }
        --ammo_;
        nightcity::Combatant target;
        target.hp = enemyHp_; target.maxHp = 18; target.armorSp = enemyArmor_;
        const auto shot = nightcity::resolveRangedAttack(
            dice_, nightcity::Weapon::AssaultRifle, nightcity::Range::R13_25,
            playerStats_.ref, nightcity::skillRank(playerSkills_,nightcity::SkillId::ShoulderArms), target, enemyStats_.ref, enemyStats_.dex, nightcity::skillRank(enemySkills_,nightcity::SkillId::Evasion), false,
            -nightcity::effectiveActionPenalty(hp_,30,nightcity::deriveCriticalInjuryEffects(playerInjuries_))
            -nightcity::deriveCriticalInjuryEffects(playerInjuries_).rangedVisionPenalty
            -nightcity::deriveCriticalInjuryEffects(playerInjuries_).handActionPenalty);
        char detail[112];
        if (!shot.hit) {
          if(language_) std::snprintf(detail,sizeof(detail),"Выстрел: %d против СЛ %d — промах.",shot.attackRoll,shot.dv);
          else std::snprintf(detail,sizeof(detail),"Shot: %d vs DV %d - miss.",shot.attackRoll,shot.dv);
          append(detail);
          append(language_ ? "Очередь прошивает металлический стеллаж. Противник пригибается, но остаётся в бою." :
                             "The burst tears through a metal shelf. The guard ducks but stays in the fight.");
        } else {
          enemyHp_ = target.hp; enemyArmor_ = target.armorSp;
          if(language_) std::snprintf(detail,sizeof(detail),"Попадание: %d; урон %d; броня врага %d.",shot.attackRoll,shot.applied.hpDamage,enemyArmor_);
          else std::snprintf(detail,sizeof(detail),"Hit: %d; damage %d; enemy SP %d.",shot.attackRoll,shot.applied.hpDamage,enemyArmor_);
          append(detail);
          append(enemyHp_ <= 0 ? (language_ ? "Охранник падает за ящики. На складе снова слышен только гул вентиляции." :
                                               "The guard drops behind the crates. Only the ventilation hum remains.") :
                                 (language_ ? "Попадание заставляет охранника отшатнуться. Он всё ещё держит оружие." :
                                               "The hit drives the guard back. He is still holding his weapon."));
          if (shot.damage.critical || shot.applied.criticalInjuryRequired) {
            const auto injury = nightcity::rollAndRecordCriticalInjury(dice_,target,enemyInjuries_,false);
            enemyDeathSavePenalty_=target.deathSavePenalty;
            enemyHp_ = target.hp;
            std::snprintf(detail,sizeof(detail),language_?"Критическая травма: %s (%d).":"Critical injury: %s (%d).",
                          localizedCriticalInjuryName(false,injury.total,language_!=0),injury.total);
            append(detail);
          }
        }
        checkCombatEnd();
      } else if (row == 3) {
        if (!combatRound_.playerStandardAction()) { append(language_?"Обычное действие уже потрачено.":"Standard action already used."); break; }
        if (clue_ > 0) {
          --clue_;
          combatRound_.enemy.standardAvailable=false;
          append(language_?"Ты используешь найденный код, чтобы отвлечь охранника. Он теряет возможность прицельно атаковать в этом ходу.":"You use the access clue to distract the guard. He loses his standard action this turn.");
        } else {
          append(language_?"Ты прижимаешься к бетонной опоре. Она закрывает тебя от прямой линии огня, но не делает неуязвимым.":"You take cover behind a concrete pillar. It breaks the direct line of fire, but does not make you invulnerable.");
        }
      } else if (row == 4) {
        if (medkits_ <= 0) { append(language_?"Аптечек больше нет.":"No medkits."); break; }
        if (!combatRound_.playerStandardAction()) { append(language_?"Обычное действие уже потрачено.":"Standard action already used."); break; }
        --medkits_; const int beforeHp=hp_; hp_ += 8; if (hp_ > 30) hp_ = 30;
        char medLine[96]; std::snprintf(medLine,sizeof(medLine),language_?"Ты используешь аптечку: восстановлено %d ПЗ.":"You use the medkit: %d HP restored.",hp_-beforeHp); append(medLine);
        append(language_?"Аптечка не устраняет критические травмы и не заменяет стабилизацию.":"A medkit does not clear critical injuries or replace stabilization.");
      } else if (row == 5) {
        const auto injuryEffects=nightcity::deriveCriticalInjuryEffects(playerInjuries_);
        if(injuryEffects.handDisabled) { append(language_?"Нельзя перезарядить оружие: кисть повреждена.":"Cannot reload: hand is disabled."); break; }
        if (!combatRound_.playerStandardAction()) { append(language_?"Обычное действие уже потрачено.":"Standard action already used."); break; }
        const int loaded=8-ammo_; ammo_ = 8;
        char reloadLine[96]; std::snprintf(reloadLine,sizeof(reloadLine),language_?"Ты меняешь магазин: добавлено %d патронов.":"You replace the magazine: %d rounds loaded.",loaded); append(reloadLine);
        append(language_?"Винтовка снова готова к стрельбе.":"Your rifle is ready to fire again.");
      } else if (row == 6) {
        append(language_?"Ты проверяешь сектор и заканчиваешь ход. Противник получает возможность действовать.":"You check the sector and end your turn. The enemy gets its opportunity to act.");
        finishPlayerTurn();
      } else if (row == 7) {
        if (!combatRound_.playerStandardAction()) { append(language_?"Обычное действие уже потрачено.":"Standard action already used."); break; }
        append(hp_<=0?(language_?"Ты пытаешься остановить кровотечение и стабилизировать смертельное ранение.":"You try to stop the bleeding and stabilize a mortal wound."):(language_?"Ты осматриваешь ранения и готовишь инструменты для медицинской помощи.":"You examine your injuries and prepare your medical supplies."));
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
              append(language_?"Стабилизация прошла успешно. Ты возвращаешься в сознание с 1 ПЗ.":"Stabilization successful: character restored from mortal state at 1 HP."); success=true;
            }
          }
          if(!success) append(attempted?(language_?"Стабилизация не удалась: результат проверки ниже СЛ.":"Stabilization failed: check did not meet DV."):(language_?"Для стабилизации нужен навык первой помощи или парамедика.":"First Aid or Paramedic skill required for stabilization."));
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
                  char line[128]; std::snprintf(line,sizeof(line),language_?"Лечение: устранена травма «%s», результат %d / СЛ %d.":"Treatment: %s cleared, result %d / DV %d.",
                    localizedCriticalInjuryName(head!=0,roll,language_!=0),check.total,dv); append(line); treated=true;
                } else {
                  char line[96]; std::snprintf(line,sizeof(line),language_?"Лечение не удалось: %d / СЛ %d.":"Treatment failed: %d / DV %d.",check.total,dv); append(line); treated=true;
                }
              }
            }
          }
          if(!treated) append(language_?"Нет травм, которые можно вылечить сейчас, или не хватает медицинского навыка.":"No treatable injury or required medical skill.");
        }
            } else {
        screen_ = Screen::Log;
      }
      break;
    }
    case Screen::Result:
      // A result acknowledgement must never silently create a fresh campaign.
      // Keep all character/campaign state and return to the front menu.
      screen_ = Screen::Menu;
      resumeScreen_ = Screen::Menu;
      append(language_?"Итог контракта сохранён. Новую миссию можно начать из главного меню.":"Contract result saved. Start a new mission from the main menu.");
      break;
    case Screen::Log:
      screen_ = Screen::Combat; break;
  }
  if (screen_ != Screen::Menu && screen_ != Screen::Character && screen_ != Screen::Settings && screen_ != Screen::Rules && screen_ != Screen::Info) resumeScreen_=screen_;
  saveCampaign();
  requestUpdate();
}


void NightCityRedActivity::checkCombatEnd() {
  if (!playerDead_ && enemyHp_ > 0) return;
  finished_ = enemyHp_ <= 0 && !playerDead_;
  if (finished_) {
    eddies_ += 180; rep_++;
    append(language_ ? "Охранник обезврежен. Серверная теперь доступна — контракт выполнен." :
                       "The guard is down. The server room is accessible; contract complete.");
    append(language_ ? "Рэй должен заплатить. Награда: 180 эдди и 1 репутация." :
                       "Ray still owes you. Reward: 180 eddies and 1 reputation.");
  } else {
    append(language_ ? "Ты больше не можешь продолжать бой. Контракт провален; придётся искать другой путь." :
                       "You can no longer continue the fight. Contract failed; another approach is needed.");
  }
  screen_ = Screen::Result;
}
void NightCityRedActivity::enemyTurn() {
  if (screen_ != Screen::Combat || combatRound_.phase != nightcity::CombatPhase::EnemyTurn) return;
  combatRound_.enemyMoveMetres(combatRound_.enemy.movementRemaining);
  append(language_ ? "Охранник перебегает к укрытию и высовывается из-за бетонной опоры." :
                     "The guard rushes for cover and leans out from a concrete pillar.");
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
      std::snprintf(line,sizeof(line),language_?"Враг промахнулся: атака %d, защита/СЛ %d.":"Enemy missed: attack %d, defense/DV %d.",incoming.attackRoll,mayDodge?incoming.defenderRoll:incoming.dv);
      append(line);
      append(language_ ? "Пуля ударяет в стену рядом с тобой. Осколки бетона сыплются на пол." :
                         "The round strikes the wall beside you. Concrete chips scatter across the floor.");
    } else {
      std::snprintf(line,sizeof(line),language_?"Враг попал: атака %d, урон %d ПЗ, броня %d.":"Enemy hit: attack %d, damage %d HP, SP %d.",incoming.attackRoll,incoming.applied.hpDamage,armor_);
      append(line);
      append(language_ ? "Выстрел охранника находит цель. Броня смягчает удар, но боль остаётся." :
                         "The guard's shot finds its mark. Armor softens the impact, but the pain is real.");
    }
    if(incoming.hit && (incoming.damage.critical || incoming.applied.criticalInjuryRequired)) {
      const auto injury=nightcity::rollAndRecordCriticalInjury(dice_,player,playerInjuries_,false);
      // These restrictions apply on the turn immediately following the injury,
      // not again on every later turn merely because the injury remains.
      if(injury.total==10) pendingNoActionNextTurn_=true;
      playerDeathSavePenalty_=player.deathSavePenalty;
      std::snprintf(line,sizeof(line),language_?"Критическая травма тела: %s (%d).":"Critical body injury: %s (%d).",localizedCriticalInjuryName(false,injury.total,language_!=0),injury.total);
      append(line);
    }
  }
  const bool over = playerDead_ || enemyHp_ <= 0;
  combatRound_.finishEnemyTurn(over);
  if(screen_==Screen::Combat && combatRound_.phase==nightcity::CombatPhase::PlayerTurn) {
    if(pendingNoActionNextTurn_) { combatRound_.player.standardAvailable=false; pendingNoActionNextTurn_=false; append(language_?"Травма позвоночника: обычное действие в этом ходу недоступно.":"Spinal injury: standard action unavailable this turn."); }
    if(pendingNoMoveNextTurn_) { combatRound_.player.movementRemaining=0; pendingNoMoveNextTurn_=false; append(language_?"Травма уха: перемещение в этом ходу недоступно.":"Ear injury: movement unavailable this turn."); }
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
    std::snprintf(deathLine,sizeof(deathLine),language_?"Спасбросок ТЕЛО %d: %s, штраф %d.":"BODY death save %d: %s, penalty %d.",playerStats_.body,survived?(language_?"успех":"survived"):(language_?"провал":"failed"),playerDeathSavePenalty_);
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
  state.screen=static_cast<int>((screen_==Screen::Menu || screen_==Screen::Character || screen_==Screen::Settings || screen_==Screen::Rules || screen_==Screen::Info) ? resumeScreen_ : screen_);
  state.role=role_; state.hp=hp_;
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
  screen_=static_cast<Screen>(state.screen); resumeScreen_=screen_; role_=state.role; hp_=state.hp;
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
  int x=0,y=0;
  // Read touch input BEFORE Back: wasReleased(Back) internally probes the
  // touch stream for the header-back gesture and consumes ordinary taps too.
  // Doing that first made every help icon and menu tap disappear.
  const bool sdkLongPress = mappedInput.wasScreenLongPress(x,y);
  const bool screenTap = sdkLongPress ? false : mappedInput.wasScreenTapped(x,y);
  if (!sdkLongPress && !screenTap) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      if (screen_==Screen::Info) screen_=infoReturnScreen_;
      else if (screen_==Screen::Character || screen_==Screen::Settings || screen_==Screen::Rules) screen_=Screen::Menu;
      else shelf::leave(renderer, mappedInput);
      requestUpdate();
    }
    return;
  }
  // Support both the SDK's live long-press event and the release-time
  // duration fallback. A help gesture must never activate the underlying row.
  if (sdkLongPress || mappedInput.tapWasHeldLong()) {
    int topic=-1;
    switch(screen_) {
      case Screen::Menu: topic=(y>=170&&y<555)?24+(y-170)/55:-1; break;
      case Screen::Settings: topic=18; break;
      case Screen::Intro: topic=19; break;
      case Screen::Briefing: topic=20; break;
      case Screen::Character: topic=(characterPage_==0)?21:22; break;
      case Screen::Rules: topic=23; break;
      case Screen::Role:
        if(y>=180&&y<245) topic=0; else if(y<310) topic=1; else if(y<375) topic=2; else if(y<440) topic=3; else if(y<505) topic=4;
        break;
      case Screen::Choice:
        if(y>=185&&y<250) topic=5; else if(y<320) topic=6; else if(y<390) topic=7;
        break;
      case Screen::Combat:
        if(y>=500 && y<716 && x>=14 && x<466) {
          const int col=(x-14)/151;
          const int gridRow=(y-500)/72;
          const int action=gridRow*3+col;
          if(action>=0 && action<9) topic=8+action;
        }
        break;
      default: topic=-1; break;
    }
    if(topic>=0) { infoTopic_=topic; infoReturnScreen_=screen_; screen_=Screen::Info; requestUpdate(); return; }
  }
  switch(screen_) {
    case Screen::Menu:
      if(y>=170 && y<555) {
        const int row=(y-170)/55;
        if(x>405) { infoTopic_=24+row; infoReturnScreen_=screen_; screen_=Screen::Info; }
        else choose(row);
      }
      break;
    case Screen::Character:
      if(y<145 && x>405) { infoTopic_=(characterPage_==0)?21:22; infoReturnScreen_=screen_; screen_=Screen::Info; }
      else if(y>=700) choose(0);
      else if(y>=620) choose(1);
      break;
    case Screen::Settings:
      if(y>=170 && y<300) {
        if(x>405) { infoTopic_=18; infoReturnScreen_=screen_; screen_=Screen::Info; }
        else choose(0);
      } else if(y>=320 && y<470) {
        if(x>405) { infoTopic_=18; infoReturnScreen_=screen_; screen_=Screen::Info; }
        else choose(1);
      } else if(y>=680) choose(2);
      break;
    case Screen::Rules:
      if(y<170 && x>405) { infoTopic_=23; infoReturnScreen_=screen_; screen_=Screen::Info; }
      else if(y>=680) choose(2);
      else if(y>=600) choose(0);
      else if(y>=540) choose(1);
      break;
    case Screen::Info: choose(0); break;
    case Screen::Intro: if(x>405) { infoTopic_=19; infoReturnScreen_=screen_; screen_=Screen::Info; } else choose(0); break;
    case Screen::Role:
      if(y>=180 && y<245) { if(x>405){infoTopic_=0;infoReturnScreen_=screen_;screen_=Screen::Info;}else choose(0); }
      else if(y>=245 && y<310) { if(x>405){infoTopic_=1;infoReturnScreen_=screen_;screen_=Screen::Info;}else choose(1); }
      else if(y>=310 && y<375) { if(x>405){infoTopic_=2;infoReturnScreen_=screen_;screen_=Screen::Info;}else choose(2); }
      else if(y>=375 && y<440) { if(x>405){infoTopic_=3;infoReturnScreen_=screen_;screen_=Screen::Info;}else choose(3); }
      else if(y>=440 && y<505) { if(x>405){infoTopic_=4;infoReturnScreen_=screen_;screen_=Screen::Info;}else choose(4); }
      break;
    case Screen::Briefing: if(x>405) { infoTopic_=20; infoReturnScreen_=screen_; screen_=Screen::Info; } else choose(0); break;
    case Screen::Choice:
      if(y>=185 && y<250) { if(x>405){infoTopic_=5;infoReturnScreen_=screen_;screen_=Screen::Info;}else choose(0); }
      else if(y>=250 && y<320) { if(x>405){infoTopic_=6;infoReturnScreen_=screen_;screen_=Screen::Info;}else choose(1); }
      else if(y>=320 && y<390) { if(x>405){infoTopic_=7;infoReturnScreen_=screen_;screen_=Screen::Info;}else choose(2); }
      break;
    case Screen::Combat:
      if(y>=500 && y<716 && x>=14 && x<466) {
        const int col=(x-14)/151;
        const int gridRow=(y-500)/72;
        const int action=gridRow*3+col;
        if(action>=0 && action<9) choose(action);
      }
      break;
    case Screen::Result: choose(0); break;
    case Screen::Log: choose(0); break;
  }
}
void NightCityRedActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const int w=renderer.getScreenWidth();
  renderer.fillRect(0,0,w,58,true);
  // Book-like monochrome masthead: compact type, measured conservative width,
  // centred in the 480 px viewport instead of relying on display-font metrics.
  const char* appTitle="NIGHT CITY RED";
  const int headerFont=UI_12_FONT_ID;
  const int titleWidth=14*9;
  renderer.drawText(headerFont,(w-titleWidth)/2,18,appTitle,false);
  renderer.fillRect(14,56,w-28,2,true);
  char line[96];
  // Only use font families registered by CrossPlay at startup. The
  // previous NOTOSANS_14/16 and custom display IDs are not registered on X4 Pro,
  // so EpdFont silently skipped most glyphs (digits/punctuation still appeared).
  // UI_10, NOTOSANS_12 and UI_12 are registered and include Cyrillic.
  const int textFont = language_
      ? (fontSize_==0 ? UI_10_FONT_ID :
         (fontSize_==1 ? NOTOSANS_12_FONT_ID : UI_12_FONT_ID))
      : (fontSize_==0 ? toybox::kUiFontId :
         (fontSize_==2 ? toybox::kDisplayFontId : toybox::kUiFontId));
  auto drawTextFit = [&](int font,int x,int y,const char* value,bool inverted,int maxRows=24) {
    const int maxGlyphs = fontSize_==0 ? 40 : (fontSize_==2 ? 28 : 32);
    std::string remaining=value ? value : "";
    int row=0;
    while(!remaining.empty() && row<maxRows && y+row*32<renderer.getScreenHeight()-18) {
      size_t bytes=0; int glyphs=0; size_t lastSpace=std::string::npos;
      while(bytes<remaining.size() && glyphs<maxGlyphs) {
        const unsigned char c=static_cast<unsigned char>(remaining[bytes]);
        size_t step=(c<0x80)?1:((c&0xE0)==0xC0?2:((c&0xF0)==0xE0?3:4));
        if(bytes+step>remaining.size()) step=1;
        if(c==' ') lastSpace=bytes;
        bytes+=step; ++glyphs;
      }
      if(bytes<remaining.size() && lastSpace!=std::string::npos && lastSpace>0) bytes=lastSpace;
      std::string part=remaining.substr(0,bytes);
      while(!part.empty() && part.back()==' ') part.pop_back();
      renderer.drawText(font,x,y+row*32,part.c_str(),inverted);
      remaining.erase(0,bytes);
      while(!remaining.empty() && remaining[0]==' ') remaining.erase(0,1);
      ++row;
    }
  };
  const char* roleNames[]={"SOLO","NETRUNNER","TECH","MEDTECH","FIXER"};
  const char* roleNamesRu[]={"СОЛО","НЕТРАННЕР","ТЕХНИК","МЕДТЕХ","ФИКСЕР"};
  switch(screen_) {
    case Screen::Menu: {
      // Editorial/rulebook layout: strong masthead, numbered entries and fine rules.
      drawTextFit(textFont,18,88,language_?"СОДЕРЖАНИЕ":"CONTENTS",true);
      drawTextFit(textFont,18,120,language_?"Кампании / Ночной город":"Campaign / Night City",true);
      const char* menuRu[]={"НОВАЯ ИГРА","ПРОДОЛЖИТЬ","КАРТОЧКА ИГРОКА","СОХРАНИТЬ","ЗАГРУЗИТЬ","НАСТРОЙКИ","ПРАВИЛА ИГРЫ"};
      const char* menuEn[]={"NEW GAME","CONTINUE","PLAYER CARD","SAVE GAME","LOAD GAME","SETTINGS","GAME RULES"};
      for(int i=0;i<7;++i) {
        const int y=170+i*55;
        renderer.fillRect(18,y-9,w-36,1,true);
        char number[8]; std::snprintf(number,sizeof(number),"%02d",i+1);
        drawTextFit(textFont,22,y,number,true);
        drawTextFit(textFont,66,y,language_?menuRu[i]:menuEn[i],true);
        drawTextFit(textFont,w-38,y,"›",true);
      }
      renderer.fillRect(18,555,w-36,1,true);
      drawTextFit(textFont,18,590,language_?"КОСНИТЕСЬ ПУНКТА ДЛЯ ВЫБОРА":"TAP AN ENTRY TO SELECT",true);
      drawTextFit(textFont,18,635,language_?"УДЕРЖИВАЙТЕ ДЛЯ СПРАВКИ":"HOLD AN ENTRY FOR HELP",true);
      drawTextFit(textFont,18,710,language_?"BACK  /  К СПИСКУ ИГР":"BACK  /  RETURN TO SHELF",true);
      break;
    }
    case Screen::Character:
      drawTextFit(textFont,438,78,"?",true);
      drawTextFit(textFont,14,78,language_?"КАРТОЧКА ИГРОКА":"PLAYER CARD",true);
      if (characterPage_ == 0) {
        drawTextFit(textFont,14,118,language_?"СОСТОЯНИЕ / ПРОГРЕСС":"STATUS / PROGRESS",true);
        std::snprintf(line,sizeof(line),language_?"РОЛЬ: %s":"ROLE: %s",(language_?roleNamesRu:roleNames)[role_>=0&&role_<5?role_:0]);
        drawTextFit(textFont,14,158,line,true);
        std::snprintf(line,sizeof(line),language_?"ПЗ %d/30  БР %d":"HP %d/30  SP %d",hp_,armor_);
        drawTextFit(textFont,14,198,line,true);
        std::snprintf(line,sizeof(line),language_?"ПАТР %d  АПТ %d":"AMMO %d  MED %d",ammo_,medkits_);
        drawTextFit(textFont,14,238,line,true);
        std::snprintf(line,sizeof(line),language_?"ЭБ %d  РЕП %d":"ED %d  REP %d",eddies_,rep_);
        drawTextFit(textFont,14,278,line,true);
        std::snprintf(line,sizeof(line),language_?"ХОД %d  УЛИКИ %d":"TURN %d  CLUES %d",turn_,clue_);
        drawTextFit(textFont,14,318,line,true);
        drawTextFit(textFont,14,366,language_?"ХАРАКТЕРИСТИКИ":"ATTRIBUTES",true);
        std::snprintf(line,sizeof(line),language_?"ИНТ %d РЕФ %d ЛОВ %d":"INT %d REF %d DEX %d",playerStats_.intStat,playerStats_.ref,playerStats_.dex);
        drawTextFit(textFont,14,406,line,true);
        std::snprintf(line,sizeof(line),language_?"ТЕХ %d ХЛАД %d ВОЛЯ %d":"TECH %d COOL %d WILL %d",playerStats_.tech,playerStats_.cool,playerStats_.will);
        drawTextFit(textFont,14,446,line,true);
        std::snprintf(line,sizeof(line),language_?"УДАЧА %d СКО %d":"LUCK %d MOVE %d",playerStats_.luck,playerStats_.move);
        drawTextFit(textFont,14,486,line,true);
        std::snprintf(line,sizeof(line),language_?"ТЕЛО %d ЭМП %d":"BODY %d EMP %d",playerStats_.body,playerStats_.emp);
        drawTextFit(textFont,14,526,line,true);
        std::snprintf(line,sizeof(line),language_?"ШТРАФ СПАСБРОСКА %d":"DEATH SAVE PENALTY %d",playerDeathSavePenalty_);
        drawTextFit(textFont,14,566,line,true);
        std::snprintf(line,sizeof(line),language_?"ТРАВМЫ Т:%u Г:%u":"INJURY B:%u H:%u",static_cast<unsigned>(playerInjuries_.bodyMask),static_cast<unsigned>(playerInjuries_.headMask));
        drawTextFit(textFont,14,606,line,true);
      } else {
        drawTextFit(textFont,14,118,language_?"НАВЫКИ / УРОВЕНЬ":"SKILLS / RANK",true);
        const char* namesEn[]={"HANDGUN","SHOULDER ARMS","AUTOFIRE","BRAWLING","MELEE","EVASION","ATHLETICS","STEALTH","PERCEPTION","CONCENTRATION","FIRST AID","PARAMEDIC","SURGERY"};
        const char* namesRu[]={"ПИСТОЛЕТЫ","СТРЕЛКОВОЕ","АВТОМАТИЧЕСКИЙ ОГОНЬ","ДРАКА","БЛИЖНИЙ БОЙ","УКЛОНЕНИЕ","АТЛЕТИКА","СКРЫТНОСТЬ","ВОСПРИЯТИЕ","СОСРЕДОТОЧЕННОСТЬ","ПЕРВАЯ ПОМОЩЬ","ПАРАМЕДИЦИНА","ХИРУРГИЯ"};
        const char** names=language_?namesRu:namesEn;
        const int ranks[]={playerSkills_.handgun,playerSkills_.shoulderArms,playerSkills_.autofire,playerSkills_.brawling,playerSkills_.melee,playerSkills_.evasion,playerSkills_.athletics,playerSkills_.stealth,playerSkills_.perception,playerSkills_.concentration,playerSkills_.firstAid,playerSkills_.paramedic,playerSkills_.surgery};
        for (int i=0;i<13;++i) {
          std::snprintf(line,sizeof(line),"%s  %d",names[i],ranks[i]);
          drawTextFit(textFont,14,158+i*38,line,true);
        }
      }
      drawTextFit(textFont,14,660,language_?(characterPage_==0?"ВНИЗ: НАВЫКИ":"ВВЕРХ: СОСТОЯНИЕ"):(characterPage_==0?"DOWN: SKILLS PAGE":"UP: STATUS PAGE"),true);
      drawTextFit(textFont,14,714,language_?"НАЗАД В МЕНЮ":"BACK TO MENU",true);
      break;
    case Screen::Intro:
      drawTextFit(textFont,438,105,"?",true);
      drawTextFit(textFont,14,105,language_?"НОЧНОЙ ГОРОД / 2077":"NIGHT CITY / 2077",true);
      drawTextFit(textFont,14,165,language_?"Дождь смывает неон с улиц Хейвуда.":"Rain drags neon down Heywood's streets.",true);
      drawTextFit(textFont,14,215,language_?"В баре «Последний шанс»":"At the cheap Last Chance bar,",true);
      drawTextFit(textFont,14,255,language_?"тебя ждёт незнакомец по имени Рэй.":"a stranger named Ray is waiting for you.",true);
      drawTextFit(textFont,14,315,language_?"Он предлагает 500 эдди за чип,":"He offers 500 eddies for a data chip,",true);
      drawTextFit(textFont,14,355,language_?"который украли у «Тигриных когтей».":"stolen from the Tiger Claws.",true);
      drawTextFit(textFont,14,415,language_?"Рэй не говорит, что на нём записано.":"Ray won't say what's stored on it.",true);
      drawTextFit(textFont,14,485,language_?"Сначала реши, кем ты будешь в этом городе.":"First, decide who you are in this city.",true);
      drawTextFit(textFont,14,570,language_?"КОСНИСЬ, ЧТОБЫ ПРОДОЛЖИТЬ":"TAP TO CONTINUE",true);
      break;
    case Screen::Role:
      drawTextFit(textFont,14,88,language_?"КТО ТЫ В НОЧНОМ ГОРОДЕ?":"WHO ARE YOU IN NIGHT CITY?",true);
      drawTextFit(textFont,14,135,language_?"Роль задаёт твою специализацию.":"Your role defines your specialty.",true);
      drawTextFit(textFont,20,190,language_?"СОЛО — оружие и тактика [?]":"SOLO — weapons and tactics [?]",true);
      drawTextFit(textFont,20,250,language_?"НЕТРАННЕР — цифровые сети [?]":"NETRUNNER — digital networks [?]",true);
      drawTextFit(textFont,20,310,language_?"ТЕХНИК — техника и устройства [?]":"TECH — machines and devices [?]",true);
      drawTextFit(textFont,20,370,language_?"МЕДТЕХ — медицина и хирургия [?]":"MEDTECH — medicine and surgery [?]",true);
      drawTextFit(textFont,20,430,language_?"ФИКСЕР — сделки и связи [?]":"FIXER — deals and contacts [?]",true);
      drawTextFit(textFont,14,530,language_?"Сейчас выбор меняет описание истории.":"For now, the choice changes story flavour.",true);
      drawTextFit(textFont,14,575,language_?"Боевые навыки персонажа пока общие.":"Character combat skills are shared for now.",true);
      break;
    case Screen::Briefing:
      drawTextFit(textFont,438,110,"?",true);
      drawTextFit(textFont,14,110,language_?"БРИФИНГ: СКЛАД НА УЛИЦЕ 6-Й":"BRIEFING: 6TH STREET WAREHOUSE",true);
      drawTextFit(textFont,14,165,language_?"Цель: забрать чип из серверной.":"Objective: retrieve the chip from the server room.",true);
      drawTextFit(textFont,14,215,language_?"Склад охраняют люди «Тигриных когтей».":"Tiger Claws gang members guard the warehouse.",true);
      drawTextFit(textFont,14,265,language_?"По словам Рэя, груз привезли ночью.":"Ray says the shipment arrived overnight.",true);
      drawTextFit(textFont,14,315,language_?"У тебя 120 эдди, винтовка и аптечка.":"You have 120 eddies, a rifle and one medkit.",true);
      drawTextFit(textFont,14,365,language_?"Тревога привлечёт подкрепление.":"An alarm could bring reinforcements.",true);
      drawTextFit(textFont,14,435,language_?"Можно искать тихий вход, договориться":"You can find a quiet entrance, negotiate,",true);
      drawTextFit(textFont,14,475,language_?"или получить код доступа через терминал.":"or obtain an access code at the terminal.",true);
      drawTextFit(textFont,14,560,language_?"КОСНИСЬ, ЧТОБЫ ВЫБРАТЬ ПОДХОД":"TAP TO CHOOSE YOUR APPROACH",true);
      break;
    case Screen::Choice:
      drawTextFit(textFont,14,100,language_?"КАК ПОПАСТЬ ВНУТРЬ?":"HOW WILL YOU GET INSIDE?",true);
      drawTextFit(textFont,438,205,"?",true);
      drawTextFit(textFont,14,185,language_?"1. ТИХО: проверка Скрытности":"1. SNEAK: Stealth skill check",true);
      drawTextFit(textFont,14,225,language_?"Успех: тайный вход и +40 эдди.":"Success: hidden entrance and +40 eddies.",true);
      drawTextFit(textFont,438,295,"?",true);
      drawTextFit(textFont,14,275,language_?"2. ПОДКУП: заплатить 30 эдди":"2. BRIBE: pay 30 eddies",true);
      drawTextFit(textFont,14,315,language_?"Риск: охрана может поднять тревогу.":"Risk: guards may raise the alarm.",true);
      drawTextFit(textFont,438,385,"?",true);
      drawTextFit(textFont,14,365,language_?"3. ТЕРМИНАЛ: найти код доступа":"3. TERMINAL: search for an access code",true);
      drawTextFit(textFont,14,405,language_?"Улика даст преимущество в бою.":"A clue gives you an edge in combat.",true);
      drawTextFit(textFont,14,510,language_?"Выбор необратим для этого контракта.":"This choice is permanent for this contract.",true);
      break;
    case Screen::Combat: {
      drawTextFit(textFont,14,76,language_?"БОЙ — ВАШ ХОД":"COMBAT — YOUR TURN",true);
      // Player and enemy status are aligned in two equal-width columns.
      std::snprintf(line,sizeof(line),language_?"ТЫ %dПЗ / %dБР":"YOU %dHP / %dSP",hp_,armor_);
      drawTextFit(textFont,18,120,line,true);
      std::snprintf(line,sizeof(line),language_?"ВРАГ %dПЗ / %dБР":"FOE %dHP / %dSP",enemyHp_,enemyArmor_);
      drawTextFit(textFont,250,120,line,true);
      std::snprintf(line,sizeof(line),language_?"РАУНД %d":"ROUND %d",combatRound_.round);
      drawTextFit(textFont,18,160,line,true);
      drawTextFit(textFont,250,160,alarm_?(language_?"ТРЕВОГА: ДА":"ALARM: YES"):(language_?"ТРЕВОГА: НЕТ":"ALARM: NO"),true);
      std::snprintf(line,sizeof(line),language_?"ХОДЬБА %dм":"MOVE %dm",combatRound_.player.movementRemaining);
      drawTextFit(textFont,18,198,line,true);
      drawTextFit(textFont,250,198,combatRound_.player.standardAvailable?(language_?"ДЕЙСТВИЕ: ЕСТЬ":"ACTION: READY"):(language_?"ДЕЙСТВИЕ: НЕТ":"ACTION: USED"),true);

      // Narrative is placed in the middle and wrapped within its own area.
      renderer.fillRect(18,232,w-36,1,true);
      {
        std::string recent[3]; int count=0; size_t end=log_.size();
        while(end>0 && count<3) {
          size_t start=log_.rfind('\n',end-1);
          start=(start==std::string::npos)?0:start+1;
          recent[2-count]=log_.substr(start,end-start);
          ++count;
          if(start==0) break;
          end=start-1;
        }
        int y=252;
        for(int i=3-count;i<3 && y<470;++i) {
          drawTextFit(textFont,22,y,recent[i].c_str(),true,2);
          y+=70;
        }
      }
      renderer.fillRect(18,482,w-36,1,true);

      // Nine equally sized action targets: three columns and three rows.
      const char* actionsRu[]={"ШАГ","БЕГ","ОГОНЬ","ТАКТИКА","АПТЕЧКА","ЗАРЯДКА","КОНЕЦ ХОДА","ЛЕЧЕНИЕ","ЖУРНАЛ"};
      const char* actionsEn[]={"MOVE","RUN","FIRE","TACTICS","MEDKIT","RELOAD","END TURN","FIRST AID","EVENT LOG"};
      for(int action=0;action<9;++action) {
        const int col=action%3, gridRow=action/3;
        const int x=14+col*151, y=500+gridRow*72;
        renderer.fillRect(x,y,143,58,true);
        renderer.fillRect(x+2,y+2,139,54,false);
        char number[4]; std::snprintf(number,sizeof(number),"%d",action+1);
        drawTextFit(textFont,x+7,y+10,number,true,1);
        drawTextFit(textFont,x+30,y+18,language_?actionsRu[action]:actionsEn[action],true,1);
      }
      break;
    }
    case Screen::Settings: {
      drawTextFit(textFont,18,88,language_?"НАСТРОЙКИ":"SETTINGS",true);
      drawTextFit(textFont,18,124,language_?"ПАРАМЕТРЫ ИНТЕРФЕЙСА":"DISPLAY PREFERENCES",true);
      renderer.fillRect(18,158,w-36,2,true);
      drawTextFit(textFont,18,190,language_?"01  ЯЗЫК":"01  LANGUAGE",true);
      drawTextFit(textFont,18,232,language_?"РУССКИЙ":"ENGLISH",true);
      drawTextFit(textFont,18,272,language_?"КОСНИТЕСЬ, ЧТОБЫ ИЗМЕНИТЬ":"TAP TO CHANGE",true);
      renderer.fillRect(18,310,w-36,1,true);
      drawTextFit(textFont,18,348,language_?"02  РАЗМЕР ШРИФТА":"02  FONT SIZE",true);
      drawTextFit(textFont,18,392,fontSize_==0?(language_?"МАЛЕНЬКИЙ":"SMALL"):(fontSize_==1?(language_?"СРЕДНИЙ":"MEDIUM"):(language_?"БОЛЬШОЙ":"LARGE")),true);
      drawTextFit(textFont,18,438,language_?"КОСНИТЕСЬ, ЧТОБЫ ИЗМЕНИТЬ":"TAP TO CYCLE SIZE",true);
      renderer.fillRect(18,482,w-36,1,true);
      drawTextFit(textFont,18,530,language_?"Изменения сохраняются":"Changes are saved",true);
      drawTextFit(textFont,18,562,language_?"автоматически на устройстве.":"automatically on this device.",true);
      drawTextFit(textFont,18,710,language_?"BACK  /  В ГЛАВНОЕ МЕНЮ":"BACK  /  MAIN MENU",true);
      break;
    }
    case Screen::Rules: {
      drawTextFit(textFont,438,82,"?",true);
      drawTextFit(textFont,14,82,language_?"ПРАВИЛА ИГРЫ":"GAME RULES",true);
      const char* ruTitles[]={"Проверки действий","Бой и ходы","Ранения и лечение","Роли и развитие"};
      const char* enTitles[]={"Skill checks","Combat and turns","Wounds and healing","Roles and progress"};
      drawTextFit(textFont,14,132,language_?ruTitles[rulesPage_]:enTitles[rulesPage_],true);
      const char* ru[][5]={
        {"Проверка = ХАР + навык + 1d10","Сравни результат со сложностью (СЛ)","10: добавь ещё один бросок 1d10","1: вычти ещё один бросок 1d10","УДЧ даёт +1 за каждое очко"},
        {"Инициатива = РЕФ + 1d10","Ход: перемещение + обычное действие","Перемещение: до СКО × 2 метров","Бег даёт второе перемещение","Атаки зависят от дистанции и защиты"},
        {"ПЗ определяют состояние ранения","Тяжёлое: −2 ко всем действиям","Смертельное: −4 и спасбросок каждый ход","Провал спасброска означает смерть","Стабилизация: СЛ 10 / 13 / 15"},
        {"Роль даёт особую ролевую способность","Навык прибавляется к проверке","Снаряжение влияет на возможности","О.Р. развивают навыки и роль","Полный набор правил — в книге"}
      };
      const char* en[][5]={
        {"Check = STAT + skill + 1d10","Compare the total against the DV","10: add one extra 1d10 roll","1: subtract one extra 1d10 roll","Each Luck point adds +1"},
        {"Initiative = REF + 1d10","Turn: movement + one action","Movement: up to MOVE x 2 metres","Run grants a second move","Attacks depend on range and defense"},
        {"HP determines wound state","Seriously wounded: −2 to actions","Mortally wounded: −4 and death saves","Fail a death save and you die","Stabilization DV: 10 / 13 / 15"},
        {"A role grants a special ability","Skills add to relevant checks","Gear affects what you can do","Improvement points raise skills/roles","See the rulebook for full rules"}
      };
      for(int i=0;i<5;++i) drawTextFit(textFont,14,190+i*68,language_?ru[rulesPage_][i]:en[rulesPage_][i],true);
      drawTextFit(textFont,14,600,language_?"ВНИЗ: СЛЕДУЮЩАЯ":"DOWN: NEXT",true);
      drawTextFit(textFont,14,650,language_?"ВВЕРХ: ПРЕДЫДУЩАЯ":"UP: PREVIOUS",true);
      drawTextFit(textFont,14,710,language_?"НАЗАД В МЕНЮ":"BACK TO MENU",true);
      break;
    }
    case Screen::Info: {
      drawTextFit(textFont,14,90,language_?"СПРАВКА":"HELP",true);
      const char* ru[][3]={
        {"Соло — боевой специалист.","Силен в тактике и перестрелках.","Роль помогает в бою."},
        {"Нетраннер — сетевой хакер.","Работает с цифровыми системами.","Сети требуют отдельной механики."},
        {"Техник ремонтирует и создаёт.","Работает с инструментами и техникой.","Его роль — инженерная."},
        {"Медтех лечит и стабилизирует.","Использует меднавыки и хирургию.","Помогает команде выжить."},
        {"Фиксер ведёт переговоры.","Использует связи и сделки.","Находит нужные ресурсы."},
        {"Проверка Скрытности определяет успех.","Успех даёт преимущество перед боем.","Провал может поднять тревогу."},
        {"Подкуп тратит евробаксы.","Это попытка избежать тревоги.","Условия сделки задаёт сценарий."},
        {"Взлом даёт доступ или сведения.","Нужен подходящий навык.","Результат зависит от проверки."},
        {"Двигайтесь в пределах дистанции.","Запас движения ограничен ходом.","Травмы могут замедлить вас."},
        {"Бег тратит основное действие.","Даёт дополнительное перемещение.","После другого действия бег недоступен."},
        {"Тратятся действие и патрон.","Учитываются дистанция и защита.","Броня снижает урон."},
        {"Тактический выбор тратит действие.","Используйте улику или укрытие.","Доступность зависит от сцены."},
        {"Аптечка восстанавливает часть ПЗ.","Тратит основное действие.","Не лечит критические травмы."},
        {"Перезарядка заполняет магазин.","Тратит основное действие.","Повреждённой рукой не перезарядить."},
        {"Завершите ход и передайте его врагу.","Неиспользованные действия пропадают.","Новый раунд идёт по инициативе."},
        {"Медпроверки лечат травмы.","Первая помощь стабилизирует.","Некоторые травмы лечит хирург."},
        {"Здесь показаны события кампании.","Журнал помогает следить за исходами.","Старые записи могут исчезать."},
        {"Главное меню управляет кампанией.","Новая игра начинает контракт с нуля.","Продолжить возвращает к текущему этапу."},
        {"Здесь выбирается язык и размер шрифта.","Настройки сохраняются на устройстве.","Размер можно менять между малым, средним и крупным."},
        {"Это вступление к кампании.","Оно задаёт место и завязку истории.","Нажмите, чтобы создать персонажа."},
        {"Здесь изложена цель контракта.","Нужно вернуть украденный чип.","Далее выберите способ проникновения."},
        {"Первая страница карточки игрока.","Показывает роль, ресурсы и характеристики.","Травмы и штрафы тоже учитываются."},
        {"Вторая страница карточки игрока.","Здесь показаны ранги навыков.","Ранг добавляется к подходящим проверкам."},
        {"Краткий справочник по Cyberpunk RED.","Листайте разделы кнопками ВВЕРХ и ВНИЗ.","Формулы и пороги приведены по книге правил."},
        {"Начать новую кампанию с нуля.","Текущий прогресс будет заменён.","Используйте сохранение, если хотите вернуться позже."},
        {"Продолжить текущую кампанию.","Открывается последний игровой этап.","Если сохранения нет, начните новую игру."},
        {"Открыть карточку персонажа.","Здесь характеристики, ресурсы и травмы.","Вторая страница содержит навыки."},
        {"Сохранить текущий прогресс.","Состояние кампании записывается на устройство.","Автосохранение также работает после действий."},
        {"Загрузить сохранённую кампанию.","Текущее состояние будет заменено.","Повреждённое сохранение не загрузится."},
        {"Открыть настройки игры.","Здесь можно сменить язык и размер шрифта.","Настройки сохраняются автоматически."},
        {"Открыть краткий справочник правил.","Здесь собраны основные механики.","Полные правила — в книге Cyberpunk RED."}
      };
      const char* en[][3]={
        {"Solo is a combat specialist.","Strong in tactics and firefights.","The role helps in combat."},
        {"Netrunner is a network hacker.","Works with digital systems.","Networks use separate mechanics."},
        {"Tech repairs and creates gear.","Works with tools and machines.","An engineering-focused role."},
        {"Medtech treats and stabilizes.","Uses medical skills and surgery.","Helps the crew survive."},
        {"Fixer negotiates and connects.","Uses contacts and deals.","Finds scarce resources."},
        {"A Stealth check decides success.","Success gives an advantage.","Failure may raise the alarm."},
        {"A bribe costs eddies.","It may avoid raising the alarm.","The scenario sets the terms."},
        {"Hacking can reveal data or access.","Use an appropriate skill.","The check determines the result."},
        {"Move up to your remaining distance.","Movement is limited each turn.","Injury can reduce movement."},
        {"Run spends your standard action.","It adds extra movement distance.","You cannot run after using an action."},
        {"Spend your action and ammunition.","The attack uses range and defense.","Armor reduces damage."},
        {"Spend an action on a tactical choice.","Use clues or take cover.","Some choices depend on the scene."},
        {"A medkit restores a limited amount.","It consumes your standard action.","It does not clear critical injuries."},
        {"Reload restores the magazine.","It consumes your standard action.","A disabled hand prevents reloading."},
        {"End your turn and pass to the enemy.","Unused actions are lost.","The next round follows initiative."},
        {"Medical checks treat injuries.","First Aid or Paramedic can stabilize.","Some injuries need surgery."},
        {"Review recent campaign events.","Use the log to follow outcomes.","Older entries may scroll away."},
        {"The main menu manages the campaign.","New Game starts a fresh contract.","Continue returns to the current stage."},
        {"Choose the interface language and font size here.","Settings are saved on the device.","Choose small, medium or large text."},
        {"This is the campaign introduction.","It establishes the setting and premise.","Tap to create your character."},
        {"This screen explains the contract goal.","Recover the stolen chip.","Choose an approach next."},
        {"First page of the player card.","Shows role, resources and attributes.","Injuries and penalties are included."},
        {"Second page of the player card.","Lists all skill ranks.","Ranks add to relevant checks."},
        {"A short Cyberpunk RED reference.","Use UP and DOWN to browse sections.","Formulas and thresholds follow the rulebook."},
        {"Start a new campaign from the beginning.","Current progress will be replaced.","Save first if you want to return later."},
        {"Continue the current campaign.","The latest game stage is restored.","If there is no save, start a new game."},
        {"Open the player character card.","Review attributes, resources and injuries.","The second page lists skills."},
        {"Save current progress.","Campaign state is written to device storage.","Automatic saving also runs after actions."},
        {"Load a saved campaign.","The current state will be replaced.","A damaged save cannot be loaded."},
        {"Open game settings.","Change the language and font size here.","Settings are saved automatically."},
        {"Open the short rules reference.","It summarizes the core mechanics.","Full rules are in the Cyberpunk RED book."}
      };
      for(int i=0;i<3;++i) drawTextFit(textFont,14,170+i*72,language_?ru[infoTopic_][i]:en[infoTopic_][i],true);
      drawTextFit(textFont,14,710,language_?"НАЗАД":"BACK",true);
      break;
    }
    case Screen::Result:
      drawTextFit(textFont,14,150,language_?(finished_?"КОНТРАКТ ВЫПОЛНЕН":"КОНТРАКТ ПРОВАЛЕН"):(finished_?"CONTRACT COMPLETE":"CONTRACT FAILED"),true);
      drawTextFit(textFont,14,230,language_?"КОСНИТЕСЬ, ЧТОБЫ ВЕРНУТЬСЯ":"TAP TO RETURN TO MENU",true);
      break;
    case Screen::Log:
      drawTextFit(textFont,14,82,language_?"ЖУРНАЛ СОБЫТИЙ":"EVENT LOG",true);
      // Wrap long narrative entries and keep the newest readable lines.
      {
        std::string visible[10];
        int count=0;
        size_t pos=0;
        while(pos<log_.size()) {
          size_t end=log_.find('\n',pos);
          if(end==std::string::npos) end=log_.size();
          std::string entry=log_.substr(pos,end-pos);
          while(!entry.empty()) {
            size_t take=entry.size()>23?23:entry.size();
            if(take<entry.size()) {
              size_t space=entry.rfind(' ',take);
              if(space!=std::string::npos && space>10) take=space;
            }
            std::string part=entry.substr(0,take);
            if(count==10) {
              for(int k=1;k<10;++k) visible[k-1]=visible[k];
              count=9;
            }
            visible[count++]=part;
            entry.erase(0,take);
            while(!entry.empty() && entry[0]==' ') entry.erase(0,1);
          }
          pos=end+1;
        }
        int y=140;
        for(int row=0;row<count && y<610;++row,y+=48)
          drawTextFit(textFont,14,y,visible[row].c_str(),true);
      }
      drawTextFit(textFont,14,650,language_?"КОСНИТЕСЬ ДЛЯ ВОЗВРАТА":"TAP TO RETURN",true);
      break;
  }
  renderer.displayBuffer();
}
