#include "..\include\PenguinRacerLeader.h"
#include "syati.h"

#define GET_NERVE(cls, nerve) (&Nrv##cls::nerve::sInstance)

extern "C" {
bool __kAutoMap_80049c40(NPCActor *);
void __kAutoMap_80048e10(
    NPCActor *,
    const JMapInfoIter
        &); // initDefaultPosAndQuat__2MRFP8NPCActorRC12JMapInfoIter
}

namespace NrvPenguinRacerLeader {
FULL_NERVE(PenguinRacerLeaderNrvWait, PenguinRacerLeader, Wait);
FULL_NERVE(PenguinRacerLeaderNrvPre, PenguinRacerLeader, Pre);
FULL_NERVE(PenguinRacerLeaderNrvReady, PenguinRacerLeader, Ready);
FULL_NERVE(PenguinRacerLeaderNrvPost, PenguinRacerLeader, Post);
FULL_NERVE(PenguinRacerLeaderNrvTalk, PenguinRacerLeader, Talk);
FULL_NERVE(PenguinRacerLeaderNrvTakeOutStar, PenguinRacerLeader, TakeOutStar);
}; // namespace NrvPenguinRacerLeader

PenguinRacerLeader::PenguinRacerLeader(const char *pName)
    : PenguinRacer(pName), mTakeOutStar(), mCameraInfo() {}

void PenguinRacerLeader::init(const JMapInfoIter &rIter) {
  __kAutoMap_80048e10(this, rIter);
  initModel();

  MR::connectToSceneNpc(this);
  MR::initLightCtrl(this);

  initSensor();

  initSound(8, "PenguinRacerLeader", &mTranslation, false);
  initShadow();
  initBind();
  initEffectKeeper(1, nullptr, false);
  MR::onCalcGravity(this);

  initColor(rIter);
  initEtc(rIter);

  mTalkCtrl = MR::createTalkCtrl(this, rIter, "PenguinRacerLeader",
                                 TVec3f(0.0f, 130.0f, 0.0f), nullptr);
  MR::onRootNodeAutomatic(mTalkCtrl);

  MR::registerBranchFunc(
      mTalkCtrl, TalkMessageFunc(this, &PenguinRacerLeader::branchFunc));
  MR::registerEventFunc(mTalkCtrl,
                        TalkMessageFunc(this, &PenguinRacerLeader::eventFunc));

  initNerve(GET_NERVE(PenguinRacerLeader, PenguinRacerLeaderNrvWait), 0);

  if (mRaceDisabled == 0) {
    MR::declarePowerStar(this);
    RaceManagerFunction::entryRacerOthers(this);
    initRailRider(rIter);
    mTakeOutStar = new TakeOutStar(
        this, "TakeOutStar", "TakeOutStar",
        GET_NERVE(PenguinRacerLeader, PenguinRacerLeaderNrvTakeOutStar), 0);
  }

  MR::addToAttributeGroupSearchTurtle(this);
  mLodCtrl = MR::createLodCtrlNPC(this, rIter);
  makeActorAppeared();

  MR::initMultiActorCamera(this, rIter, &mCameraInfo, "会話"); // conversation

  NPCActorItem item("PenguinRacerLeader");
  MR::getNPCItemData(&item, 0);
  equipment(item, false);
}

bool PenguinRacerLeader::branchFunc(u32 state) {
  if (state == 0) {
    return MR::isStageStatePowerStarAppeared();
  }

  if (state == 1) {
    return RaceManagerFunction::getRaceRank() == 1;
  }

  return false;
}

bool PenguinRacerLeader::eventFunc(u32 state) {
  if (state == 0) {
    RaceManagerFunction::startRaceWithWipe();
  }

  if (state == 1) {
    if (mTakeOutStar->takeOut()) {
      MR::endMultiActorCamera(this, mCameraInfo, "会話", false, 0);
      return true;
    }
    return false;
  }

  return true;
}

void PenguinRacerLeader::exeWait() {
  if (!tryReaction() && MR::tryTalkNearPlayerAndStartTalkAction(this) &&
      mRaceDisabled == 0) {
    MR::startMultiActorCameraTargetSelf(this, mCameraInfo, "会話", 0);
    setNerve(GET_NERVE(PenguinRacerLeader, PenguinRacerLeaderNrvPre));
  }
}

void PenguinRacerLeader::exePre() {
  if (!MR::tryTalkNearPlayerAtEndAndStartTalkAction(this)) {
    return;
  }

  if (MR::tryTalkSelectLeft(mTalkCtrl)) {
    RaceManagerFunction::startRaceWithWipe();
    setNerve(GET_NERVE(PenguinRacerLeader, PenguinRacerLeaderNrvReady));
  } else {
    MR::endMultiActorCamera(this, mCameraInfo, "会話", false, 0);
    setNerve(GET_NERVE(PenguinRacerLeader, PenguinRacerLeaderNrvWait));
  }
}

void PenguinRacerLeader::exeReady() {}

void PenguinRacerLeader::exePost() {
  MR::tryStartTalkAction(this);
  if (!MR::tryTalkForceAtEnd(mTalkCtrl)) {
    return;
  }

  MR::endMultiActorCamera(this, mCameraInfo, "会話", true, 0);

  if (RaceManagerFunction::getRaceRank() == 1) {
    setNerve(GET_NERVE(PenguinRacerLeader, PenguinRacerLeaderNrvTalk));
  } else {
    MR::forceKillPlayerByGroundRace();
    setNerve(GET_NERVE(PenguinRacerLeader, PenguinRacerLeaderNrvReady));
  }
}

void PenguinRacerLeader::exeTalk() {
  if (!tryReaction()) {
    MR::tryTalkNearPlayerAndStartTalkAction(this);
  }
}

void PenguinRacerLeader::exeTakeOutStar() {}

void PenguinRacerLeader::resetRacer(const RaceManager *pRaceManager) {
  PenguinRacer::resetRacer(pRaceManager);
  turnToPlayer(180.0f);
  calcAndSetBaseMtx();
  MR::startMultiActorCameraTargetSelf(this, mCameraInfo, "会話", 0);
  setNerve(GET_NERVE(PenguinRacerLeader, PenguinRacerLeaderNrvPost));
}

void PenguinRacerLeader::exitRacer() { PenguinRacer::exitRacer(); }
