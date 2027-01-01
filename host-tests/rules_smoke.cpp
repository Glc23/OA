#include "../game/NightCityRules.h"
#include "../game/NightCityCampaignSave.h"
#include <cassert>
#include <string>

int main() {
  nightcity::Dice zeroDice{0};
  assert(zeroDice.d10()>=1 && zeroDice.d10()<=10);
  assert(nightcity::rangedDv(static_cast<nightcity::Weapon>(99),nightcity::Range::R0_6)==-1);
  assert(nightcity::rangedDv(nightcity::Weapon::Pistol,static_cast<nightcity::Range>(99))==-1);
  nightcity::Dice dice{12345};
  const auto check=nightcity::skillCheck(dice,5,6,15);
  assert(check.die>=1 && check.die<=10);
  assert(check.total==5+6+check.die);
  assert(nightcity::rangedDv(nightcity::Weapon::AssaultRifle,nightcity::Range::R26_50)==13);
  assert(nightcity::rangedDv(nightcity::Weapon::Pistol,nightcity::Range::R201_400)==-1);

  // DV equality is a hit; an impossible range band cannot be hit.
  assert(nightcity::rangedAttackHitsDv(13,13));
  assert(!nightcity::rangedAttackHitsDv(12,13));
  assert(!nightcity::rangedAttackHitsDv(20,-1));

  nightcity::Combatant target;
  target.hp=30; target.armorSp=7;
  auto blocked=nightcity::applyAttackDamage(target,7);
  assert(blocked.hpDamage==0 && target.hp==30 && target.armorSp==7);
  auto penetrated=nightcity::applyAttackDamage(target,10);
  assert(penetrated.hpDamage==3 && target.hp==27 && target.armorSp==6);
  auto crit=nightcity::applyAttackDamage(target,0,false,5);
  assert(crit.hpDamage==5 && target.hp==22 && target.armorSp==6);

  nightcity::CombatTurn turn(6);
  assert(turn.movementRemaining==12);
  assert(turn.spendMovement(5));
  assert(turn.spendStandardAction());
  assert(!turn.spendStandardAction());
  assert(turn.movementRemaining==7);
  nightcity::CombatTurn runner(5);
  assert(!runner.spendRun(5));
  assert(runner.spendMovement(1));
  assert(runner.spendRun(5));
  assert(runner.movementRemaining==19);
  assert(runner.spendMovement(19));
  assert(!runner.spendMovement(1));

  nightcity::Dice initiativeDice{2468};
  const int a=nightcity::rollInitiative(initiativeDice,8);
  const int b=nightcity::rollInitiative(initiativeDice,6);
  assert(a>=9 && a<=18 && b>=7 && b<=16);
  int tiedA=12, tiedB=12;
  nightcity::rerollInitiativeTie(initiativeDice,8,6,tiedA,tiedB);
  assert(tiedA!=tiedB);
  const auto order=nightcity::rollInitiativeOrder(initiativeDice,8,6);
  assert(order.first>order.second);
  assert(order.firstIsA ? order.first>=9 : order.second>=9);

  nightcity::Combatant shotTarget;
  nightcity::Dice shotDice{9876};
  const auto shot=nightcity::resolveRangedAttack(shotDice,nightcity::Weapon::AssaultRifle,
      nightcity::Range::R26_50,8,6,shotTarget,7,5,2,false);
  assert(shot.dv==13);
  assert(shot.attackRoll>=15 && shot.attackRoll<=24);
  if(shot.hit) assert(shot.damage.diceCount==5 && shot.applied.hpDamage>=0);

  const int faces1[]={2,6,4,6};
  const int faces2[]={1,6,3,5};
  assert(nightcity::criticalInjuryTriggered(faces1,4));
  assert(!nightcity::criticalInjuryTriggered(faces2,4));
  const auto injury=nightcity::rollCriticalInjury(dice);
  assert(injury.die1>=1 && injury.die1<=6 && injury.die2>=1 && injury.die2<=6);
  assert(injury.total==injury.die1+injury.die2);
  assert(std::string(nightcity::criticalInjuryName(false,2))=="Отсечённая рука");
  assert(std::string(nightcity::criticalInjuryName(false,4))=="Коллапс лёгкого");
  assert(std::string(nightcity::criticalInjuryName(true,3))=="Травма мозга");
  assert(nightcity::criticalInjuryRaisesDeathSavePenalty(true,9));
  assert(!nightcity::criticalInjuryRaisesDeathSavePenalty(false,9));
  // Duplicate critical injuries are rerolled; the stored injury set stays unique.
  nightcity::InjuryState duplicateState;
  nightcity::Combatant duplicateTarget;
  duplicateState.bodyMask=static_cast<uint16_t>(1u<<(7-2));
  nightcity::Dice duplicateDice{0x778899u};
  const auto uniqueInjury=nightcity::rollAndRecordCriticalInjury(duplicateDice,duplicateTarget,duplicateState,false);
  assert(uniqueInjury.total>=2 && uniqueInjury.total<=12);
  assert((duplicateState.bodyMask&(1u<<(uniqueInjury.total-2)))!=0);
  assert(uniqueInjury.total!=7);

  nightcity::Combatant dying;
  dying.hp=0; dying.armorSp=7;
  auto stopped=nightcity::applyAttackDamage(dying,7);
  assert(stopped.hpDamage==0 && !stopped.criticalInjuryRequired && dying.deathSavePenalty==0);
  auto hit=nightcity::applyAttackDamage(dying,8);
  assert(hit.hpDamage==1 && hit.criticalInjuryRequired && dying.deathSavePenalty==1);
  nightcity::recordCriticalInjury(dying,true,9);
  assert(dying.baseDeathSavePenalty==1 && dying.deathSavePenalty==2);
  nightcity::stabilizeAtOneHp(dying);
  assert(dying.hp==1 && dying.deathSavePenalty==dying.baseDeathSavePenalty);

  nightcity::Combatant dying2;
  dying2.hp=0;
  bool passed=false;
  for(int i=0;i<100 && !dying2.dead;i++) passed=nightcity::deathSave(dice,8,dying2);
  assert(dying2.dead || passed);

  nightcity::CharacterStats stats;
  assert(stats.valid());
  stats.body=0; assert(!stats.valid());
  nightcity::SkillRanks ranks;
  assert(ranks.valid());
  ranks.handgun=10; assert(ranks.valid());
  ranks.firstAid=11; assert(!ranks.valid());
  ranks.firstAid=0; ranks.evasion=-1; assert(!ranks.valid());
  ranks.evasion=2; ranks.stealth=4; ranks.shoulderArms=6; ranks.autofire=5;
  nightcity::CharacterStats skillStats{5,8,6,5,6,5,5,5,5,5};
  assert(nightcity::skillRank(ranks,nightcity::SkillId::Stealth)==4);
  assert(nightcity::skillRank(ranks,nightcity::SkillId::Autofire)==5);
  assert(nightcity::autofireDv(nightcity::Weapon::AssaultRifle,nightcity::Range::R13_25)==17);
  assert(nightcity::autofireDv(nightcity::Weapon::Pistol,nightcity::Range::R13_25)==-1);
  assert(nightcity::skillBaseStat(skillStats,nightcity::SkillId::Stealth)==6);
  assert(nightcity::skillBaseStat(skillStats,nightcity::SkillId::ShoulderArms)==8);
  nightcity::Dice skillDice{0xABC123u};
  const auto stealthCheck=nightcity::skillCheck(skillDice,skillStats,ranks,nightcity::SkillId::Stealth,15);
  assert(stealthCheck.total==6+4+stealthCheck.die);
  nightcity::InjuryState injuries;
  nightcity::Combatant wounded; wounded.hp=0;
  assert(nightcity::recordCriticalInjury(wounded,injuries,true,9));
  assert(wounded.baseDeathSavePenalty==1 && injuries.headMask!=0);
  assert(!nightcity::recordCriticalInjury(wounded,injuries,true,9));
  assert(wounded.baseDeathSavePenalty==1);

  // Critical injury effects are derived from persistent body/head masks.
  nightcity::InjuryState effectMask;
  effectMask.bodyMask=static_cast<uint16_t>((1u<<(4-2))|(1u<<(8-2))|
      (1u<<(12-2))|(1u<<(5-2)));
  effectMask.headMask=static_cast<uint16_t>((1u<<(3-2))|(1u<<(10-2)));
  const auto effects=nightcity::deriveCriticalInjuryEffects(effectMask);
  assert(effects.movePenalty==12);
  assert(effects.recurringHpDamage==10); // independent recurring effects
  assert(effects.footMovementDamage); // broken leg is a separate movement trigger
  assert(effects.actionPenalty==2);
  assert(!effects.noMoveNextTurn && effects.cannotDodge); // this injury blocks dodge, but does not independently skip movement
  nightcity::InjuryState mapped;
  mapped.bodyMask=static_cast<uint16_t>(1u<<(11-2));
  mapped.headMask=static_cast<uint16_t>((1u<<(10-2))|(1u<<(12-2)));
  const auto mappedEffects=nightcity::deriveCriticalInjuryEffects(mapped);
  assert(mappedEffects.handActionPenalty==4 && !mappedEffects.handDisabled);
  assert(mappedEffects.recurringHpDamage==5 && !mappedEffects.noMoveNextTurn); // head injuries share one recurring-damage effect
  assert(mappedEffects.hearingPerceptionPenalty==4);
  assert(nightcity::effectiveMove(6,30,30,effects)==1);
  assert(nightcity::effectiveActionPenalty(19,40,effects)==4); // serious wound + brain injury
  assert(nightcity::effectiveActionPenalty(0,40,effects)==6); // mortal wound + brain injury
  assert(nightcity::woundState(40,40)==nightcity::WoundState::Healthy);
  assert(nightcity::woundState(39,40)==nightcity::WoundState::LightlyWounded);
  assert(nightcity::woundState(19,40)==nightcity::WoundState::SeriouslyWounded);
  assert(nightcity::woundState(0,40)==nightcity::WoundState::MortallyWounded);
  nightcity::Combatant movingWounded; movingWounded.hp=20;
  assert(nightcity::applyFootMovementInjuryDamage(movingWounded,effects,4)==0);
  assert(nightcity::applyFootMovementInjuryDamage(movingWounded,effects,5)==5);
  assert(movingWounded.hp==15);
  nightcity::InjuryState headOnly;
  headOnly.headMask=static_cast<uint16_t>((1u<<(10-2))|(1u<<(12-2)));
  const auto headEffects=nightcity::deriveCriticalInjuryEffects(headOnly);
  nightcity::Combatant headWounded; headWounded.hp=20;
  assert(headEffects.recurringHpDamage==5 && !headEffects.footMovementDamage);
  assert(nightcity::applyFootMovementInjuryDamage(headWounded,headEffects,6)==0);
  assert(headWounded.hp==20);
  nightcity::InjuryState legOnly;
  legOnly.bodyMask=static_cast<uint16_t>(1u<<(8-2));
  const auto legEffects=nightcity::deriveCriticalInjuryEffects(legOnly);
  assert(legEffects.footMovementDamage && legEffects.movePenalty==4);
  assert(nightcity::applyFootMovementInjuryDamage(headWounded,legEffects,4)==0);
  assert(nightcity::applyFootMovementInjuryDamage(headWounded,legEffects,5)==5);
  assert(headWounded.hp==15);

  // Next-turn restrictions are persisted in NCR6 while legacy saves default them off.
  nightcity::CampaignSave restrictionSave;
  restrictionSave.playerSkills[11]=4; restrictionSave.playerSkills[12]=3;
  restrictionSave.pendingNoActionNextTurn=true;
  restrictionSave.pendingNoMoveNextTurn=true;
  const std::string restrictionEncoded=nightcity::encodeCampaignSave(restrictionSave);
  nightcity::CampaignSave restrictionDecoded;
  assert(nightcity::decodeCampaignSave(restrictionEncoded,restrictionDecoded));
  assert(restrictionDecoded.pendingNoActionNextTurn && restrictionDecoded.pendingNoMoveNextTurn);
  assert(restrictionDecoded.playerSkills[11]==4 && restrictionDecoded.playerSkills[12]==3);

  // Treatment DVs follow the critical injury table; successful permanent quick
  // fixes remove only injuries explicitly eligible for that treatment.
  nightcity::InjuryState medical;
  medical.bodyMask=static_cast<uint16_t>((1u<<(7-2))|(1u<<(8-2)));
  assert(nightcity::injuryQuickFixDv(false,7,nightcity::MedicalSkill::FirstAid)==13);
  assert(nightcity::injuryTreatmentDv(false,5,nightcity::MedicalSkill::Surgery)==17);
  assert(nightcity::injuryTreatmentDv(false,6,nightcity::MedicalSkill::Surgery)==17);
  assert(nightcity::injuryTreatmentDv(false,8,nightcity::MedicalSkill::Surgery)==17);
  assert(nightcity::injuryTreatmentDv(false,12,nightcity::MedicalSkill::Surgery)==15);
  assert(nightcity::injuryTreatmentDv(false,2,nightcity::MedicalSkill::Surgery)==17);
  assert(nightcity::injuryTreatmentDv(true,9,nightcity::MedicalSkill::Paramedic)==15);
  assert(nightcity::injuryQuickFixDv(true,5,nightcity::MedicalSkill::FirstAid)==13);
  assert(nightcity::treatCriticalInjury(medical,false,7,nightcity::MedicalSkill::FirstAid,13,true));
  assert((medical.bodyMask&(1u<<(7-2)))==0);
  assert((medical.bodyMask&(1u<<(8-2)))!=0);
  assert(!nightcity::treatCriticalInjury(medical,false,8,nightcity::MedicalSkill::FirstAid,20,false));
  medical.headMask=static_cast<uint16_t>(1u<<(3-2));
  medical.deathSavePenalty=1;
  assert(nightcity::treatCriticalInjury(medical,true,3,nightcity::MedicalSkill::Surgery,17,false));
  assert(medical.deathSavePenalty==0);
  nightcity::Combatant stabilized; stabilized.hp=0; stabilized.deathSavePenalty=3; stabilized.baseDeathSavePenalty=1;
  nightcity::InjuryState stabilizationState;
  assert(nightcity::stabilizationDv(nightcity::MedicalSkill::FirstAid)==15);
  assert(nightcity::stabilizationDv(nightcity::MedicalSkill::Paramedic)==13);
  assert(nightcity::stabilizePatient(stabilized,stabilizationState,nightcity::MedicalSkill::Paramedic,13));
  assert(stabilized.hp==1 && stabilized.deathSavePenalty==1 && stabilizationState.stabilized);
  nightcity::Combatant failedStabilization; failedStabilization.hp=0;
  nightcity::InjuryState failedState;
  assert(!nightcity::stabilizePatient(failedStabilization,failedState,nightcity::MedicalSkill::FirstAid,14));
  assert(failedStabilization.hp==0 && !failedState.stabilized);
  nightcity::Dice attackDice{54321};
  nightcity::Combatant meleeTarget;
  const auto melee=nightcity::resolveMeleeAttack(attackDice,6,6,5,2,meleeTarget,2);
  assert(melee.attackTotal>=13 && melee.hits<=1);
  nightcity::Combatant brawlTarget;
  const auto brawl=nightcity::resolveBrawlingAttack(attackDice,6,4,5,2,7,brawlTarget);
  assert(brawl.attackTotal>=11 && brawl.hits<=1);
  nightcity::Combatant meleeArmor;
  meleeArmor.armorSp=11;
  const auto meleeDamage=nightcity::applyMeleeDamage(meleeArmor,7,true);
  assert(meleeDamage.hpDamage==1 && meleeArmor.armorSp==10);
  nightcity::Combatant brawlArmor;
  brawlArmor.armorSp=11;
  const auto brawlDamage=nightcity::applyMeleeDamage(brawlArmor,7,false);
  assert(brawlDamage.hpDamage==0 && brawlArmor.armorSp==11);
  nightcity::Combatant blastTarget;
  const auto blast=nightcity::resolveExplosiveAttack(attackDice,6,true,blastTarget);
  assert(blast.hit && blast.hits==1 && blast.damage>=6 && blast.damage<=36);
  const bool suppress=nightcity::resolveSuppressiveFire(attackDice,6,6,5,4);
  (void)suppress;
  const auto autoFire=nightcity::resolveAutofire(attackDice,8,6,17,4,blastTarget);
  assert(!autoFire.hit || (autoFire.hits>=1 && autoFire.hits<=4 && autoFire.damage>=2 && autoFire.damage<=48));

  // Full alternating round: movement and one standard action per combatant.
  nightcity::CombatRound round(5,true);
  assert(round.phase==nightcity::CombatPhase::PlayerTurn);
  assert(round.player.movementRemaining==10);
  assert(round.playerMoveMetres(4));
  assert(round.playerStandardAction());
  assert(!round.playerStandardAction());
  assert(round.finishPlayerTurn());
  assert(round.phase==nightcity::CombatPhase::EnemyTurn);
  assert(round.enemyMoveMetres(6));
  assert(round.enemyStandardAction());
  assert(!round.enemyStandardAction());
  assert(round.finishEnemyTurn());
  assert(round.round==2 && round.phase==nightcity::CombatPhase::PlayerTurn);
  assert(round.player.movementRemaining==10 && round.player.standardAvailable);
  nightcity::CombatRound runRound(5,true);
  assert(!runRound.playerRun());
  assert(runRound.playerMoveMetres(2));
  assert(runRound.playerRun());
  assert(runRound.player.movementRemaining==18);
  assert(!runRound.playerRun());
  assert(runRound.finishPlayerTurn());
  assert(runRound.finishEnemyTurn(true));
  assert(runRound.phase==nightcity::CombatPhase::CombatOver);

  // Enemy-first initiative must keep both actors inside round one before advancing.
  nightcity::CombatRound enemyFirst(5,false);
  assert(enemyFirst.round==1 && enemyFirst.phase==nightcity::CombatPhase::EnemyTurn);
  assert(enemyFirst.enemyStandardAction());
  assert(enemyFirst.finishEnemyTurn());
  assert(enemyFirst.round==1 && enemyFirst.phase==nightcity::CombatPhase::PlayerTurn);
  assert(enemyFirst.playerMoveMetres(3));
  assert(enemyFirst.playerStandardAction());
  assert(enemyFirst.finishPlayerTurn());
  assert(enemyFirst.round==2 && enemyFirst.phase==nightcity::CombatPhase::EnemyTurn);
  assert(enemyFirst.enemyStandardAction());
  assert(enemyFirst.finishEnemyTurn());
  assert(enemyFirst.round==2 && enemyFirst.phase==nightcity::CombatPhase::PlayerTurn);

}
