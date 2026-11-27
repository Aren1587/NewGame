#include <algorithm>
#include "../Application.h"
#include "../Utility/AsoUtility.h"
#include "../Manager/SceneManager.h"
#include "../Manager/InputManager.h"
#include "../Manager/Camera.h"
#include "../Manager/Light.h"
#include "../Object/Stage.h"
#include "../Object/Enemy.h"
#include "PauseMenu.h"
#include "GameScene.h"

namespace
{
	// 足音の初期音量
	constexpr int INIT_VOLUME = 200;
	// 最大音量
	constexpr int MAX_VOLUME = 255;
	// 音が聞こえる最大距離
	constexpr float MAX_SOUND_DISTANCE = 2000.0f;

	// 球の半径
	constexpr float BALL_RADIUS = 80.0f;
	// 球の速度
	constexpr float BALL_SPEED = 20.0f;
	// 球にかかる重力
	constexpr float BALL_GRAVITY = 0.08f;
	// ゲーム開始時の球の縦方向の速度
	constexpr float BALL_INIT_FALL_SPEED = 20.0f;
	// カメラの縦の角度を発射方向に反映する割合
	constexpr float THROW_PITCH_RATE = 0.5f;
	// 着弾後の FarClip
	constexpr float LANDED_FAR_CLIP = 1800.0f;

	// カメラから足元までの高さ
	constexpr float PLAYER_EYE_HEIGHT = 300.0f;
	// プレイヤーの当たり判定の半径
	constexpr float PLAYER_HIT_RADIUS = 100.0f;
	// 敵の当たり判定の半径
	constexpr float ENEMY_HIT_RADIUS = 100.0f;

	// モデルと球が当たっているか
	bool IsHitModel(int modelId, const VECTOR& pos, float radius)
	{
		auto info = MV1CollCheck_Sphere(modelId, -1, pos, radius);
		const bool isHit = info.HitNum > 0;

		// 当たり判定結果ポリゴン配列の後始末をする
		MV1CollResultPolyDimTerminate(info);

		return isHit;
	}

	// 鳴っていなければ再生する
	void PlayIfStopped(int soundId)
	{
		if (!CheckSoundMem(soundId))
		{
			PlaySoundMem(soundId, DX_PLAYTYPE_BACK);
		}
	}

	// 停止して解放する
	void StopAndDeleteSound(int soundId)
	{
		StopSoundMem(soundId);
		DeleteSoundMem(soundId);
	}
}

GameScene::GameScene(void)
	:
	stage_(nullptr),
	enemy_(nullptr),
	ballPos_({}),
	ballDir_({}),
	ballFallSpeed_(BALL_INIT_FALL_SPEED),
	isBallFlying_(false),
	isBallLanded_(false),
	throwStartPos_({}),
	landSeId_(-1),
	footSeId_(-1),
	enemyFootSeId_(-1)
{
}

GameScene::~GameScene(void)
{
}

void GameScene::Init(void)
{
	stage_ = std::make_unique<Stage>();
	stage_->Init();

	enemy_ = std::make_unique<Enemy>();
	enemy_->Init();

	// カメラをフリーモードにする
	SceneManager::GetInstance().GetCamera()->ChangeMode(Camera::MODE::FREE);

	landSeId_ = LoadSoundMem((Application::PATH_SE + "Aura.mp3").c_str());

	footSeId_ = LoadSoundMem((Application::PATH_SE + "FootStep.mp3").c_str());
	ChangeVolumeSoundMem(INIT_VOLUME, footSeId_);

	enemyFootSeId_ = LoadSoundMem((Application::PATH_SE + "EnemyFootStep.mp3").c_str());
	ChangeVolumeSoundMem(INIT_VOLUME, enemyFootSeId_);

	// ポーズメニューの状態
	rePress = newPress = 0;
	state_ = PauseMenu::MENU_STATE::MAIN;
}

void GameScene::Update(void)
{
	UpdatePlayerFootStep();

	stage_->Update();
	enemy_->Update();

	UpdateEnemyFootStep();

	if (!isBallFlying_ && IsThrowInput())
	{
		ThrowBall();
	}

	if (isBallFlying_)
	{
		// 投げた位置から今の球までの距離を FarClip に設定
		const float dist = VSize(VSub(ballPos_, throwStartPos_));
		SceneManager::GetInstance().GetCamera()->SetFarClip(dist);
	}

	UpdateBall();
	MovePlayer();
}

void GameScene::Draw(void)
{
	stage_->Draw();

#ifdef _DEBUG
	const VECTOR cameraPos = SceneManager::GetInstance().GetCamera()->GetPos();

	DrawFormatString(
		0, 40, 0xFFFFFF, "球座標：(%.2f, %.2f, %.2f)",
		ballPos_.x, ballPos_.y, ballPos_.z);

	DrawFormatString(
		0, 80, 0xFFFFFF, "カメラ座標：(%.2f, %.2f, %.2f)",
		cameraPos.x, cameraPos.y, cameraPos.z);
#endif // DEBUG

	enemy_->Draw();
	SetUseZBuffer3D(TRUE);

	pauseMenu_->Draw();
}

void GameScene::Release(void)
{
	StopAndDeleteSound(landSeId_);
	StopAndDeleteSound(footSeId_);
	StopAndDeleteSound(enemyFootSeId_);
}

void GameScene::UpdatePlayerFootStep(void)
{
	// 移動中は足音をループ(止まった後は最後まで鳴らす)
	if (SceneManager::GetInstance().GetCamera()->GetIsMove())
	{
		PlayIfStopped(footSeId_);
	}
}

void GameScene::UpdateEnemyFootStep(void)
{
	// 距離に応じて音量を調整
	SetVolumeByDistance(
		SceneManager::GetInstance().GetCamera()->GetPos(), enemy_->GetPos(), enemyFootSeId_);

	// 足音ループ
	PlayIfStopped(enemyFootSeId_);
}

bool GameScene::IsThrowInput(void) const
{
	return CheckHitKey(KEY_INPUT_SPACE)
		|| InputManager::GetInstance().IsPadBtnNew(
			InputManager::JOYPAD_NO::PAD1, InputManager::JOYPAD_BTN::DOWN);
}

void GameScene::ThrowBall(void)
{
	const VECTOR cameraPos = SceneManager::GetInstance().GetCamera()->GetPos();
	const VECTOR cameraAngle = SceneManager::GetInstance().GetCamera()->GetAngle();

	// カメラの向きから発射方向を求める
	MATRIX mat = MGetIdent();
	mat = MMult(mat, MGetRotX(cameraAngle.x * THROW_PITCH_RATE));
	mat = MMult(mat, MGetRotY(cameraAngle.y));
	ballDir_ = VTransform({ 0.0f, 0.0f, 1.0f }, mat);

	ballPos_ = VAdd(cameraPos, ballDir_);
	ballFallSpeed_ = 0.0f;
	throwStartPos_ = cameraPos;
	isBallLanded_ = false;
}

void GameScene::UpdateBall(void)
{
	// 敵に当たったらゲームオーバー(球は更新しない)
	if (IsPlayerHitEnemy())
	{
		SceneManager::GetInstance().ChangeScene(SceneManager::SCENE_ID::GAMEOVER);
		return;
	}

	if (!IsBallHitStage())
	{
		MoveBall();
	}
	else if (!isBallLanded_)
	{
		LandBall();
	}
}

void GameScene::MoveBall(void)
{
	const float dt = SceneManager::GetInstance().GetDeltaTime();

	ballPos_ = VAdd(ballPos_, VScale(ballDir_, BALL_SPEED * dt));

	ballFallSpeed_ -= BALL_GRAVITY * dt;
	ballPos_.y += ballFallSpeed_ * dt;

	// 地面より下に落ちたら次の球を投げられる
	isBallFlying_ = ballPos_.y >= 0.0f;
}

void GameScene::LandBall(void)
{
	// 着弾点から光を広げ、敵を向かわせる
	stage_->StartLight(ballPos_);
	enemy_->StartLight(ballPos_);
	enemy_->SetTargetPos(ballPos_);
	SceneManager::GetInstance().GetLight().IsPointLightPow(ballPos_);
	SceneManager::GetInstance().GetCamera()->SetFarClip(LANDED_FAR_CLIP);

	isBallLanded_ = true;
	isBallFlying_ = false;

	// 距離に応じた音量で着弾音を鳴らす
	SetVolumeByDistance(
		SceneManager::GetInstance().GetCamera()->GetPos(), ballPos_, landSeId_);
	PlaySoundMem(landSeId_, DX_PLAYTYPE_BACK);
}

void GameScene::MovePlayer(void)
{
	auto& camera = SceneManager::GetInstance().GetCamera();

	// カメラの次の座標を取得
	const VECTOR nextPos = camera->Move();

	// ゴールに触れたらクリア
	if (IsHitModel(stage_->GetGoalModelId(), nextPos, camera->CAMERA_RADIUS))
	{
		SceneManager::GetInstance().ChangeScene(SceneManager::SCENE_ID::CLEAR);
		return;
	}

	// 壁に当たらなければ座標を確定
	if (!IsHitModel(stage_->GetModelId(), nextPos, camera->CAMERA_RADIUS))
	{
		camera->ApplyMove(nextPos);
	}
}

bool GameScene::IsBallHitStage(void) const
{
	return IsHitModel(stage_->GetModelId(), ballPos_, BALL_RADIUS);
}

bool GameScene::IsPlayerHitEnemy(void) const
{
	VECTOR playerPos = SceneManager::GetInstance().GetCamera()->GetPos();
	playerPos.y -= PLAYER_EYE_HEIGHT;

	return AsoUtility::IsHitSpheres(
		playerPos, PLAYER_HIT_RADIUS, enemy_->GetPos(), ENEMY_HIT_RADIUS);
}

void GameScene::SetVolumeByDistance(const VECTOR& listenerPos, const VECTOR& soundPos, int soundId) const
{
	const float distance = VSize(VSub(listenerPos, soundPos));
	const float rate = std::clamp(1.0f - (distance / MAX_SOUND_DISTANCE), 0.0f, 1.0f);

	ChangeVolumeSoundMem(static_cast<int>(rate * MAX_VOLUME), soundId);
}
