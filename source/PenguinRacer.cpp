#ifdef SYATICLANGD
#include "..\include\PenguinRacer.h"
#include "..\include\RaceRail.h"
#else
#include "PenguinRacer.h"
#include "RaceRail.h"
#endif

#define GET_NERVE(cls, nerve) (&Nrv##cls::nerve::sInstance)

#include "syati.h"

bool MR::isActionStart(const LiveActor *pActor, const char *pName) {
  if (pActor->mActionKeeper->mAnimKeeper != nullptr) {
    return pActor->mActionKeeper->mAnimKeeper->isAnyAnimPlaying(pName);
  }

  return isBckPlaying(pActor->mModelManager->mXanimePlayer, pName);
}

extern "C" {
bool __kAutoMap_80049c40(NPCActor *);
void __kAutoMap_80048e10(
    NPCActor *,
    const JMapInfoIter
        &); // initDefaultPosAndQuat__2MRFP8NPCActorRC12JMapInfoIter
}

namespace {
// static const f32 sBrake = ;
static const f32 sGoalBrake = 0.005f;
static const f32 sFallBrake = 0.002f;
static const s32 sTurnFrame = 60;
static const s32 sFallFrame = 240;
static const f32 sSensorRadius = 80.0f;
static const f32 sNearClipping = 200.0f;
static const f32 sSwimSoundPlayDistance = 500.0f;
}; // namespace

namespace NrvPenguinRacer {
FULL_NERVE(PenguinRacerNrvWait, PenguinRacer, Wait);
FULL_NERVE(PenguinRacerNrvReaction, PenguinRacer, Reaction);
FULL_NERVE(PenguinRacerNrvRacePrep, PenguinRacer, RaceWait);
FULL_NERVE(PenguinRacerNrvRaceWalk, PenguinRacer, RaceWalk);
FULL_NERVE(PenguinRacerNrvRaceSwim, PenguinRacer, RaceSwim);
FULL_NERVE(PenguinRacerNrvRaceStoW, PenguinRacer, RaceStoW);
FULL_NERVE(PenguinRacerNrvRaceWtoS, PenguinRacer, RaceWtoS);
FULL_NERVE(PenguinRacerNrvRaceFall, PenguinRacer, RaceFall);
FULL_NERVE(PenguinRacerNrvRaceGoal, PenguinRacer, RaceGoal);
FULL_NERVE(PenguinRacerNrvRaceTurn, PenguinRacer, RaceTurn);
}; // namespace NrvPenguinRacer

PenguinRacer::PenguinRacer(const char *pName)
    : NPCActor(pName), mRaceDisabled(), mMoveSpeed(0.0f), mSpeed(1.0f),
      mRailPointNo() {}

void PenguinRacer::init(const JMapInfoIter &rIter) {
  __kAutoMap_80048e10(this, rIter);
  setInitPose();
  initModel();

  MR::connectToSceneNpc(this);
  MR::initLightCtrl(this);

  initSensor();

  initSound(8, "PenguinRacer", &mTranslation, false);
  initShadow();
  initBind();
  initEffectKeeper(0, nullptr, false);
  MR::onCalcGravity(this);

  initColor(rIter);

  TVec3f target;
  target.set(0.0f);
  MR::initStarPointerTarget(this, 100.0f, target);
  initEtc(rIter);

  mTalkCtrl = MR::createTalkCtrl(this, rIter, "PenguinRacer",
                                 TVec3f(0.0f, 130.0f, 0.0f), nullptr);
  MR::onRootNodeAutomatic(mTalkCtrl);

  initNerve(GET_NERVE(PenguinRacer, PenguinRacerNrvWait), 0);

  if (mRaceDisabled == 0) {
    initRailRider(rIter);
    RaceManagerFunction::entryRacerOthers(this);
  }

  MR::addToAttributeGroupSearchTurtle(this);
  mLodCtrl = MR::createLodCtrlNPC(this, rIter);
  makeActorAppeared();

  NPCActorItem item("PenguinRacer");
  MR::getNPCItemData(&item, 0);
  equipment(item, false);
}

void PenguinRacer::initModel() {
  initModelManagerWithAnm("Penguin", nullptr, nullptr, false);
}

void PenguinRacer::initSensor() {
  initHitSensor(1);
  MR::addHitSensorPush(this, "push", 8, ::sSensorRadius,
                       TVec3f(0.0f, ::sSensorRadius, 0.0f));
}

void PenguinRacer::initShadow() { MR::initShadowVolumeSphere(this, 50.0f); }

void PenguinRacer::initBind() {
  initBinder(::sSensorRadius, ::sSensorRadius, 0);
}

void PenguinRacer::initColor(const JMapInfoIter &rIter) {
  s32 color = 0;
  MR::getJMapInfoArg7NoInit(rIter, &color);

  MR::startBrk(this, "ColorChange");
  MR::setBrkFrameAndStop(this, color);
}

void PenguinRacer::initEtc(const JMapInfoIter &rIter) {
  mTalkParam.mActionWait = "RacerWait";
  mTalkParam.mActionWaitTurn = "Turn";
  mTalkParam.mActionTalk = "RacerTalk";
  mTalkParam.mActionTalkTurn = "TalkTurn";
  mActionSpin = "Spin";
  mActionTrampled = "Trampled";
  mActionPointing = "Pointing";
  mActionReaction = "Reaction";
  MR::getJMapInfoArg0NoInit(rIter, &mRaceDisabled);
}

bool PenguinRacer::tryReaction() {
  return MR::tryStartReactionAndPushNerve(
      this, GET_NERVE(PenguinRacer, PenguinRacerNrvReaction));
}

void PenguinRacer::exeReaction() {
  if (mReactTrampleAttack) {
    MR::startSound(this, "SE_SM_PENGUIN_TRAMPLED");
    MR::startSound(this, "SE_SV_PENGUIN_S_TRAMPLED");
  }

  if (isPointingSe()) {
    MR::startSound(this, "SE_SV_PENGUIN_S_POINTED_2P");
    MR::startDPDHitSound();
  }

  if (mReactSpinAttack) {
    MR::startSound(this, "SE_SV_PENGUIN_S_SPIN_HIT");
  }

  if (mReactStarPieceAttack) {
    MR::startSound(this, "SE_SV_PENGUIN_S_STAR_PIECE");
  }

  if (__kAutoMap_80049c40(this)) {
    return;
  }
}

bool PenguinRacer::receiveMsgPlayerAttack(u32 msg, HitSensor *pSender,
                                          HitSensor *pReceiver) {
  if ((MR::isMsgJetTurtleAttack(msg) || MR::isMsgStarPieceReflect(msg)) &&
      isInRace()) {
    setNerve(GET_NERVE(PenguinRacer, PenguinRacerNrvRaceFall));
    return true;
  }

  if (MR::isMsgLockOnStarPieceShoot(msg)) {
    return isInRace();
  }

  return NPCActor::receiveMsgPlayerAttack(msg, pSender, pReceiver);
}

void PenguinRacer::control() {
  if (mLodCtrl != nullptr) {
    if (MR::calcCameraDistanceZ(mTranslation) < ::sNearClipping) {
      if (!MR::isHiddenModel(this)) {
        mLodCtrl->invalidate();
        MR::hideModelAndOnCalcAnim(this);
        if (mGoodsModel0 != nullptr) {
          MR::hideModel(mGoodsModel0);
        }
        if (mGoodsModel1 != nullptr) {
          MR::hideModel(mGoodsModel1);
        }
      }
    } else {
      if (MR::isHiddenModel(this)) {
        MR::showModel(this);
        if (mGoodsModel0 != nullptr) {
          MR::showModel(mGoodsModel0);
        }
        if (mGoodsModel1 != nullptr) {
          MR::showModel(mGoodsModel1);
        }
        mLodCtrl->validate();
      }
    }
  }
  NPCActor::control();
}

void PenguinRacer::exeWait() {
  MR::startLevelSound(this, "SE_SV_LV_PENGUIN_S_CHAT");

  if (!tryReaction()) {
    MR::tryTalkNearPlayerAndStartTalkAction(this);
  }
}

void PenguinRacer::exeRaceWait() {
  if (MR::isFirstStep(this)) {
    if (MR::isInWater(mTranslation)) {
      MR::startAction(this, "RacerSwimWaitSurface");
    } else {
      MR::startAction(this, "RacerWait");
    }
    MR::setBckFrameAtRandom(this);
  }
  MR::attenuateVelocity(this, 0.9f);
}

void PenguinRacer::exeRaceWalk() {
  if (MR::isFirstStep(this)) {
    if (!MR::isBckPlaying(this, "RacerLandSwim")) {
      MR::startAction(this, "RacerLandSwim");
      MR::setBckFrameAtRandom(this);
    }
  }

  MR::startLevelSound(this, "SE_SM_LV_PENGUIN_SLIDE");

  if (MR::isNearPlayer(this, ::sSwimSoundPlayDistance)) {
    MR::startLevelSound(this, "SE_SV_LV_PENGUIN_S_RACE_SWIM");
  }

  updateMove();
}

void PenguinRacer::exeRaceSwim() {
  if (MR::isFirstStep(this)) {
    if (!MR::isActionStart(this, "RacerSwim")) {
      MR::startAction(this, "RacerSwim");
      MR::setBckFrameAtRandom(this);
    }
  }

  if (MR::isNearPlayer(this, ::sSwimSoundPlayDistance)) {
    MR::startLevelSound(this, "SE_SV_LV_PENGUIN_S_RACE_SWIM");
  }

  updateMove();
}

void PenguinRacer::exeRaceStoW() {
  if (MR::isFirstStep(this)) {
    MR::startAction(this, "RacerLandSwimSlow");
    MR::startSound(this, "SE_SM_PENGUIN_WATER_OUT");
  }

  updateMove();

  if (!isNerve(GET_NERVE(PenguinRacer, PenguinRacerNrvRaceStoW))) {
    MR::emitEffect(this, "WaterColumn");
  }
}

void PenguinRacer::exeRaceWtoS() {
  if (MR::isFirstStep(this)) {
    MR::startAction(this, "RacerSwimSlow");
    MR::startSound(this, "SE_SM_PENGUIN_WATER_IN");
  }

  updateMove();

  if (!isNerve(GET_NERVE(PenguinRacer, PenguinRacerNrvRaceWtoS))) {
    MR::emitEffect(this, "WaterColumn");
  }
}

void PenguinRacer::exeRaceFall() {
  if (MR::isFirstStep(this)) {
    if (MR::isActionStart(this, "RacerSwim")) {
    }
    MR::startAction(this, "RacerSwimDamage");
    MR::startSound(this, "SE_SV_PENGUIN_S_DAMAGE_SHELL");
  }

  MR::startLevelSound(this, "SE_SM_LV_PENGUIN_S_SWOON");

  mSpeed -= ::sFallBrake;
  if (mSpeed < 0.0f) {
    mSpeed = 0.0f;
  }
  MR::attenuateVelocity(this, 0.9f);

  updateMove();

  if (getNerveStep() >= ::sFallFrame) {
    mRailPointNo = MR::getCurrentRailPointNo(this);
    mMoveSpeed = getMoveSpeed();
    MR::startSound(this, "SE_SV_PENGUIN_S_HEAT_UP");
    setNerve(getMoveNerve());
  }
}

void PenguinRacer::exeRaceGoal() {
  mSpeed -= ::sGoalBrake;
  if (mSpeed < 0.0f) {
    mSpeed = 0.0f;
  }

  MR::attenuateVelocity(this, 0.9f);

  if (mVelocity.length() > 5.0f) {
    updateVelocity();

    if (getMoveNerve() != GET_NERVE(PenguinRacer, PenguinRacerNrvRaceSwim) &&
        !MR::isBindedGround(this)) {
      MR::addVelocityToGravity(this, 1.0f);
    }

    if (getMoveNerve() != GET_NERVE(PenguinRacer, PenguinRacerNrvRaceSwim)) {
      MR::onBind(this);
    }

    MR::decidePose(this, -mGravity, MR::getRailDirection(this), mTranslation,
                   1.0f, 0.1f, 1.0f);
  } else {
    mVelocity.zero();
    setNerve(GET_NERVE(PenguinRacer, PenguinRacerNrvRaceTurn));
  }
}

void PenguinRacer::exeRaceTurn() {
  if (MR::isFirstStep(this)) {
    if (MR::isInWater(mTranslation)) {
      MR::startAction(this, "RacerSwimWaitSurface");
    } else {
      MR::startAction(this, "RacerWait");
    }
  }

  if (getNerveStep() < ::sTurnFrame) {
    f32 intermediate = mRotation.y + 3.0f;
    mRotation.y = MR::repeatDegree(&intermediate);
  }
}

void PenguinRacer::updateMove() {
  updateVelocity();

  if (getMoveNerve() != GET_NERVE(PenguinRacer, PenguinRacerNrvRaceSwim) &&
      !MR::isBindedGround(this)) {
    MR::addVelocityToGravity(this, 1.0f);
  }

  if (getMoveNerve() != GET_NERVE(PenguinRacer, PenguinRacerNrvRaceSwim)) {
    MR::onBind(this);
  }

  updateRail();

  MR::decidePose(this, -mGravity, MR::getRailDirection(this), mTranslation,
                 1.0f, 0.1f, 1.0f);
}

void PenguinRacer::updateVelocity() {
  MR::moveCoordToNearestPos(this, mTranslation);
  TVec3f nextPointPos;
  MR::calcRailPointPos(&nextPointPos, this, MR::getNextRailPointNo(this));

  TVec3f toTarget = nextPointPos - mTranslation;
  MR::normalizeOrZero(&toTarget);

  mVelocity.add(toTarget * mSpeed);

  TVec3f velV, velH;
  TVec3f grav = mGravity;

  velV.zero();
  velH.zero();

  if (getMoveNerve() != GET_NERVE(PenguinRacer, PenguinRacerNrvRaceSwim)) {
    MR::normalizeOrZero(&grav);
    const TVec3f &v = mVelocity;
    velV.scale(grav.dot(v), grav);
    velH.sub(v, velV);
  } else {
    velV.zero();
    velH.set(mVelocity);
  }

  f32 speedMaxV = mMoveSpeed;
  f32 speedMaxH = mMoveSpeed;

  if (getMoveNerve() != GET_NERVE(PenguinRacer, PenguinRacerNrvRaceSwim)) {
    speedMaxH = mMoveSpeed;
    speedMaxV = mMoveSpeed * 5.0f;
  }

  if (velV.squared() > speedMaxV * speedMaxV) {
    velV.setLength(speedMaxV);
  }

  if (velH.squared() > speedMaxH * speedMaxH) {
    velH.setLength(speedMaxH);
  }

  mVelocity.set(velV + velH);
}

void PenguinRacer::updateRail() {
  if (MR::getCurrentRailPointNo(this) <= mRailPointNo) {
    return;
  }

  mRailPointNo = MR::getCurrentRailPointNo(this);
  mMoveSpeed = getMoveSpeed();

  if (isNerve(GET_NERVE(PenguinRacer, PenguinRacerNrvRaceFall))) {
    return;
  }

  const Nerve *moveNerve = getMoveNerve();
  if (!isNerve(moveNerve)) {
    setNerve(moveNerve);
  }
}

const Nerve *PenguinRacer::getMoveNerve() const {
  // Note: 0 means rail section is a "swim" section, non-0 means section is a
  // "walk" section

  s32 curr = 0;
  f32 next = 0;
  MR::getCurrentRailPointArg1NoInit(this, &curr);
  MR::getNextRailPointArg1NoInit(this, &next);

  if (curr != 0 && next != 0) {
    return GET_NERVE(PenguinRacer, PenguinRacerNrvRaceWalk);
  } else if (curr == 0 && next == 0) {
    return GET_NERVE(PenguinRacer, PenguinRacerNrvRaceSwim);
  } else if (curr != 0 && next == 0) {
    return GET_NERVE(PenguinRacer, PenguinRacerNrvRaceWtoS);
  } else { // (curr == 0 && next != 0)
    return GET_NERVE(PenguinRacer, PenguinRacerNrvRaceStoW);
  }
}

f32 PenguinRacer::getMoveSpeed() const {
  f32 moveSpeed = mMoveSpeed;
  MR::getCurrentRailPointArg0NoInit(this, &moveSpeed);
  return moveSpeed;
}

bool PenguinRacer::isInRace() const {
  if (isNerve(GET_NERVE(PenguinRacer, PenguinRacerNrvRaceWalk)) ||
      isNerve(GET_NERVE(PenguinRacer, PenguinRacerNrvRaceSwim)) ||
      isNerve(GET_NERVE(PenguinRacer, PenguinRacerNrvRaceStoW)) ||
      isNerve(GET_NERVE(PenguinRacer, PenguinRacerNrvRaceWtoS))) {
    return true;
  }
  return false;
}

void PenguinRacer::initRacer() { AbstractRacer::initRacer(); }

void PenguinRacer::prepRacer(const RaceManager *pRaceManager) {
  MR::invalidateClipping(this);
  mBinder->_1C = 60.0f;

  MR::moveCoordToStartPos(this);
  MR::moveTransToCurrentRailPos(this);
  mRailPointNo = 0;
  mMoveSpeed = getMoveSpeed();
  mSpeed = 1.0f;

  MR::decidePose(this, -mGravity, MR::getRailDirection(this), mTranslation,
                 1.0f, 1.0f, 1.0f);

  if (MR::isInWater(mTranslation)) {
    MR::startAction(this, "RacerSwimSurfaceSoon");
  } else {
    TVec3f pos;
    Triangle triangle;
    if (MR::getFirstPolyOnLineToMap(&pos, &triangle, mTranslation,
                                    mGravity * 1000.0f)) {
      mTranslation.set(pos);
    }
    MR::startAction(this, "RacerWalkSoon");
  }

  MR::setBckFrameAtRandom(this);
  MR::resetPosition(this);
  MR::requestMovementOn(this);
  if (mGoodsModel0 != nullptr) {
    MR::requestMovementOn(mGoodsModel0);
  }
  if (mGoodsModel1 != nullptr) {
    MR::requestMovementOn(mGoodsModel1);
  }

  setNerve(GET_NERVE(PenguinRacer, PenguinRacerNrvRacePrep));
}

void PenguinRacer::startRacer() { setNerve(getMoveNerve()); }

bool PenguinRacer::updateRacer(const RaceManager *pRaceManager) {
  f32 coord = MR::calcNearestRailCoord(pRaceManager->_100, mTranslation);
  f32 length = MR::getRailTotalLength(pRaceManager->_100);
  _18.set(_C);
  _C.set(mTranslation);
  if (__fabsf(_4 - coord) < 2000.0f) {
    _4 = coord;
  }

  if (__fabsf(_4 - length) < 100.0f) {
    return pRaceManager->isGoal(this);
  }

  return false;
}

bool PenguinRacer::goalRacer() {
  setNerve(GET_NERVE(PenguinRacer, PenguinRacerNrvRaceGoal));
  return false;
}

void PenguinRacer::loseRacer() {
  setNerve(GET_NERVE(PenguinRacer, PenguinRacerNrvRacePrep));
}

void PenguinRacer::resetRacer(const RaceManager *pRaceManager) {
  MR::onBind(this);
  mBinder->_1C = 80.0f;
  MR::setDefaultPose(this);
  mVelocity.zero();
  MR::calcGravity(this);

  if (MR::isInWater(mTranslation)) {
    MR::startAction(this, "RacerSwimWaitSoon");
  } else {
    MR::startAction(this, "RacerWaitSoon");
  }

  MR::deleteEffectAll(this);
  setNerve(GET_NERVE(PenguinRacer, PenguinRacerNrvWait));
}

void PenguinRacer::exitRacer() { MR::validateClipping(this); }
