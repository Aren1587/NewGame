#pragma once
#include <DxLib.h>
#include <memory>
#include "SceneBase.h"

class Stage;
class Enemy;

class GameScene : public SceneBase
{
public:
	// コンストラクタ
	GameScene(void);

	// デストラクタ
	~GameScene(void);

	void Init(void) override;
	void Update(void) override;
	void Draw(void) override;
	void Release(void) override;

private:
	// ステージ
	std::unique_ptr<Stage> stage_;
	// 敵
	std::unique_ptr<Enemy> enemy_;

	// 球の座標
	VECTOR ballPos_;
	// 球の発射方向
	VECTOR ballDir_;
	// 球の縦方向の速度
	float ballFallSpeed_;
	// 球が飛んでいる間は true(次の球を投げられない)
	bool isBallFlying_;
	// 球がステージに着弾済みか
	bool isBallLanded_;
	// 発射開始位置
	VECTOR throwStartPos_;

	// 効果音
	int landSeId_;
	int footSeId_;
	int enemyFootSeId_;

	// 足音の更新
	void UpdatePlayerFootStep(void);
	void UpdateEnemyFootStep(void);

	// 球の発射
	bool IsThrowInput(void) const;
	void ThrowBall(void);

	// 球の更新(敵との接触判定もここで行う)
	void UpdateBall(void);
	// 球の移動
	void MoveBall(void);
	// 球の着弾
	void LandBall(void);

	// プレイヤーの移動と、ゴール・壁との当たり判定
	void MovePlayer(void);

	// 球とステージの当たり判定
	bool IsBallHitStage(void) const;
	// プレイヤーと敵の当たり判定
	bool IsPlayerHitEnemy(void) const;

	// 距離に応じた音量調整
	void SetVolumeByDistance(const VECTOR& listenerPos, const VECTOR& soundPos, int soundId) const;
};
