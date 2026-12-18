#pragma once
#include <Application/GameObject/CharacterBase/CharacterBase.h>

class Player;
class CameraBase;
class HPGauge;
class GameScene;

template <class T>
class StateMachine;

class EnemyBase : public CharacterBase
{
public:
	EnemyBase() = default;
	virtual ~EnemyBase() = default;

	void Init() override;
	virtual void Init(int battleNo);
	void Update() override;
	void PostUpdate() override;
	void DrawLit() override;

	//---------------------------------------
	// 攻撃音
	//---------------------------------------
	void StopAttackSound()
	{	
		if (m_attackSound)
		{
			m_attackSound->Stop();
			m_attackSound.reset();
		}
	}

	//==============================================================
	// ダメージ
	//==============================================================
	void Damage(
		float dmg,
		bool isUltimate,
		bool finalHit,
		float knockBackRate
	) override;

	//==============================================================
	// 生存
	//==============================================================
	bool IsAlive() const override
	{
		return !m_isExpired && !m_isDying;
	}

	//==============================================================
	// チュートリアルの敵専用関数
	//==============================================================

	// 強制的に削除状態にする
	void SetExpired()
	{
		m_isExpired = true;
	}

	// チュートリアル用攻撃
	void SetCanAttack(bool enable)
	{
		m_canAttack = enable;
	}

	bool GetCanAttack() const
	{
		return m_canAttack;
	}

	void StartTutorialAttack();
	void StopTutorialAttack();

	bool IsTutorialAttackFinished() const
	{
		return m_tutorialAttackFinished;
	}

	void ResetTutorialAttackFinished()
	{
		m_tutorialAttackFinished = false;
	}

	//==============================================================
	// ノックバック
	//==============================================================
	void SetCanKnockBack(bool enable)
	{
		m_canKnockBack = enable;
	}

	//==============================================================
	// 攻撃関連
	//==============================================================
	void LookAtPlayer();


protected:
	void InitModelAndCollider(
		const std::string& modelPath,
		const std::string& colliderName
);

private:
	//==============================================================
	// 更新
	//==============================================================
	void UpdateDebug();

	void StartDeath();
	void UpdateDeath(float frameScale);
   
	
public:

	//==============================================================
	// ステートマシン
	//==============================================================

	std::shared_ptr<StateMachine<EnemyBase>> stateMachine;

	//==============================================================
	// アニメーション名
	//==============================================================

	// アニメ名・番号は Base に持たない
	// 各敵が Init() で設定する

	std::string animIdleName;
	std::string animWalkName;
	std::string animDashName;
	std::string animAttackName;


	//==============================================================
	// ノックバック可能か
	//==============================================================

	bool m_canKnockBack = true;

	//==============================================================
	// 障害物回避
	//==============================================================

	// 障害物を回避中か
	bool m_isAvoidingObstacle = false;

	// 回り込む方向（左：-1、右：1）
	int m_obstacleAvoidDirection = 0;

	// 障害物回避中の移動方向
	Math::Vector3 m_obstacleAvoidMoveDir =
		Math::Vector3::Zero;

	//==============================================================
	// チュートリアル専用
	//==============================================================

	bool m_canAttack = false;

	// チュートリアル攻撃中か
	bool m_isTutorialAttack = false;

	// チュートリアル攻撃を回避成功で終了したか
	bool m_tutorialAttackFinished = false;

private:
	//==============================================================
	// 死亡演出
	//==============================================================

	// 死亡アニメーションが終了したか
	bool m_isDeathAnimationEnd = false;
};