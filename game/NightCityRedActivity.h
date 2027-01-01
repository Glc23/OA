#pragma once
#include "../../activities/Activity.h"
#include <cstdint>
#include <string>
#include "NightCityRules.h"
#include "NightCityCampaignSave.h"

class NightCityRedActivity final : public Activity {
 public:
  NightCityRedActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("Ночной контракт", renderer, mappedInput) {}
  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
 private:
  enum class Screen : uint8_t { Intro, Role, Briefing, Choice, Combat, Result, Log, Menu, Character, Settings, Rules, Info };
  Screen screen_ = Screen::Menu;
  Screen resumeScreen_ = Screen::Intro;
  int characterPage_ = 0;
  int language_ = 1;
  int fontSize_ = 1; // 0 small, 1 normal, 2 large
  int rulesPage_ = 0;
  int infoTopic_ = 0;
  Screen infoReturnScreen_ = Screen::Menu;
  int role_ = 0, hp_ = 30, armor_ = 7, ammo_ = 8, eddies_ = 120, rep_ = 0;
  int clue_ = 0, turn_ = 0, enemyHp_ = 18, enemyArmor_ = 7, medkits_ = 1;
  int playerInitiative_ = 0, enemyInitiative_ = 0;
  nightcity::CharacterStats playerStats_{5,8,6,5,6,5,5,5,5,5};
  nightcity::CharacterStats enemyStats_{4,6,5,3,4,4,3,4,5,3};
  nightcity::SkillRanks playerSkills_{0,6,6,0,0,2,4,4,3,3,2,2,1};
  nightcity::SkillRanks enemySkills_{0,3,2,0,0,2,2,2,2,2,0,0,0};
  nightcity::InjuryState playerInjuries_{}, enemyInjuries_{};
  int playerDeathSavePenalty_=0, enemyDeathSavePenalty_=0;
  bool playerDead_=false, enemyDead_=false;
  bool playerActsFirst_ = true, initiativeRolled_ = false;
  bool pendingNoActionNextTurn_=false, pendingNoMoveNextTurn_=false;
  nightcity::Dice dice_{0xC0FFEEu};
  nightcity::CombatRound combatRound_{5,true};
  bool alarm_ = false, finished_ = false;
  std::string log_;
  void beginCombat();
  void choose(int row);
  void append(const char* line);
  void saveCampaign();
  bool loadCampaign();
  void enemyTurn();
  void finishPlayerTurn();
  void checkCombatEnd();
  void loadSettings();
  void saveSettings();
};
