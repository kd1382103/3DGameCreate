#include "BossState.h"
#include <Application/GameObject/Boss/BossBase.h>
#include <Application/GameObject/Player/Player/Player.h>
#include <Application/Scene/SceneManager.h>
#include <Application/main.h>

namespace
{
	// 攻撃予知が終わり、回避受付も終わるアニメ時間
	constexpr float kPredictionEndTime = 14.0f;

	// 攻撃判定が出ているアニメ時間
	constexpr float kHitStartTime = 15.0f;
	constexpr float kHitEndTime = 25.0f;

	using AttackType = BossBase::BossAttackType;

	// 攻撃パターン(コンボの攻撃順)
	const std::vector<AttackType> kAttackPatterns[] =
	{
		{ AttackType::Attack1, AttackType::Attack2, AttackType::Attack3 },
		{ AttackType::Attack1, AttackType::Attack1, AttackType::Attack2 },
		{ AttackType::Attack2, AttackType::Attack1, AttackType::Attack3 },
		{ AttackType::Attack1, AttackType::Attack3 }
	};

	// 現在の攻撃パターンの、現在の番号の攻撃ステートへ遷移する
	void ChangeToCurrentAttack(BossBase& owner)
	{
		switch (owner.m_attackPattern[owner.m_attackPatternIndex])
		{
		case AttackType::Attack1:
			owner.stateMachine->ChangeState(
				std::make_unique<BossStateAttack1>()
			);
			break;

		case AttackType::Attack2:
			owner.stateMachine->ChangeState(
				std::make_unique<BossStateAttack2>()
			);
			break;

		case AttackType::Attack3:
			owner.stateMachine->ChangeState(
				std::make_unique<BossStateAttack3>()
			);
			break;
		}
	}
}

// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////
// 待機ステート
// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////

void BossStateIdle::Enter(BossBase& owner)
{
	owner.PlayAnimationAuto("Idel");
}

void BossStateIdle::Update(BossBase& owner)
{
	auto player = owner.m_wpPlayer.lock();
	if (!player) return;

	float dist = (player->GetPos() - owner.m_nowPos).Length();

	// プレイヤーが近づいたら移動へ
	if (dist < owner.detectRange)
	{
		owner.stateMachine->ChangeState(std::make_unique<BossStateWalk>());
	}
}

// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////
// 移動ステート
// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////

void BossStateMove::Update(BossBase& owner)
{
	const float frameScale =
		Application::Instance()
		.GetFPSController()
		.GetFrameScale();

	const float dt =
		frameScale *
		SceneManager::Instance().GetTimeScale() *
		owner.GetTimeScale();

	auto player = owner.m_wpPlayer.lock();
	if (!player) return;

	//========================================
	// プレイヤー方向
	//========================================
	Math::Vector3 dir =
		player->GetPos() -
		owner.m_nowPos;

	dir.y = 0;

	if (dir.LengthSquared() < 0.00001f)
	{
		return;
	}

	dir.Normalize();

	//========================================
	// キャラクター回転
	//========================================
	{
		Math::Vector3 nowDir =
			owner.GetForward();

		nowDir.y = 0;

		if (nowDir.LengthSquared() > 0.00001f)
		{
			nowDir.Normalize();

			float dot =
				std::clamp(
					nowDir.Dot(dir),
					-1.0f,
					1.0f
				);

			float angle = acos(dot);

			Math::Vector3 cross =
				nowDir.Cross(dir);

			if (cross.y < 0)
			{
				angle = -angle;
			}

			float rotSpeed =
				DirectX::XMConvertToRadians(
					owner.m_rotationSpeedDeg
				) * dt;

			angle =
				std::clamp(
					angle,
					-rotSpeed,
					rotSpeed
				);

			owner.m_angleY += angle;
		}
	}

	//========================================
	// 移動
	//========================================
	owner.m_nowPos +=
		dir *
		owner.m_moveSpeed *
		dt;
}

// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////
// 歩きステート
// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////

void BossStateWalk::Enter(BossBase& owner)
{
	owner.PlayAnimationAuto("Work");
}

void BossStateWalk::Update(BossBase& owner)
{
	BossStateMove::Update(owner);

	auto player = owner.m_wpPlayer.lock();
	if (!player) return;

	float dist =
		(player->GetPos() - owner.m_nowPos).Length();

	if (dist < owner.m_attackDist)
	{
		//---------------------------------------
		// 攻撃パターンがまだ作られていない場合
		//---------------------------------------
		if (!owner.m_isComboStarted)
		{
			int pattern =
				rand() % static_cast<int>(std::size(kAttackPatterns));

			owner.m_attackPattern = kAttackPatterns[pattern];

			owner.m_attackPatternIndex = 0;
			owner.m_isComboStarted = true;
		}

		//---------------------------------------
		// 最初の攻撃へ
		//---------------------------------------
		ChangeToCurrentAttack(owner);
	}
}

// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////
// 走りステート
// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////

void BossStateDash::Enter(BossBase& owner)
{
	owner.PlayAnimationAuto("Run");
}

// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////
// 攻撃ステート(攻撃1〜3共通)
// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////

void BossStateAttackBase::Enter(BossBase& owner)
{
	//---------------------------------------
	// 攻撃アニメーション開始
	//---------------------------------------
	owner.PlayAnimationAuto(m_animName, false);
	owner.m_attackHitOnce = false;
	owner.m_attackSEPlayed = false;

	//---------------------------------------
	// 攻撃予知開始
	//---------------------------------------
	owner.m_preAttackActive = true;
	owner.m_preAttackAlpha = 1.0f;
	owner.m_preAttackTimer = 0.0f;
	owner.m_preAttackScale = 1.0f;

	owner.m_preAttackPos =
		owner.m_nowPos +
		Math::Vector3(0, 2.0f, 0);

	//---------------------------------------
	// 回避受付開始
	//---------------------------------------
	auto player = owner.m_wpPlayer.lock();

	if (player)
	{
		player->m_canDodge = true;
	}
}

void BossStateAttackBase::Update(BossBase& owner)
{
	const float frameScale =
		Application::Instance()
		.GetFPSController()
		.GetFrameScale();

	const float dt =
		frameScale *
		SceneManager::Instance().GetTimeScale() *
		owner.GetTimeScale();

	float t =
		owner.m_animator.GetAnimeCurrentTime();
	//---------------------------------------
// 攻撃時の踏み込み
//---------------------------------------
	const float lungeStartFrame = 5.0f;
	const float lungeEndFrame = 14.0f;

	if (t >= lungeStartFrame && t <= lungeEndFrame)
	{
		// 現在の正面方向
		Math::Vector3 forward = owner.GetForward();
		forward.y = 0.0f;

		if (forward.LengthSquared() > 0.0001f)
		{
			forward.Normalize();
		}

		// Playerの方向を取得
		auto player = owner.m_wpPlayer.lock();

		float assistDistance = 0.0f;

		if (player)
		{
			Math::Vector3 toTarget =
				player->GetPos() - owner.m_nowPos;

			toTarget.y = 0.0f;

			float distance = toTarget.Length();

			if (distance > 0.001f)
			{
				toTarget.Normalize();

				//-----------------------------------
				// Playerの方向へ少しずつ旋回
				//-----------------------------------
				float dot = std::clamp(
					forward.Dot(toTarget),
					-1.0f,
					1.0f
				);

				float crossY =
					forward.z * toTarget.x -
					forward.x * toTarget.z;

				float angleDiff = atan2f(crossY, dot);

				const float maxTurn =
					DirectX::XMConvertToRadians(5.0f) * dt;

				float turnAngle = std::clamp(
					angleDiff,
					-maxTurn,
					maxTurn
				);

				owner.m_angleY += turnAngle;

				//-----------------------------------
				// 旋回後の正面方向
				//-----------------------------------
				forward = owner.GetForward();
				forward.y = 0.0f;

				if (forward.LengthSquared() > 0.0001f)
				{
					forward.Normalize();
				}

				//-----------------------------------
				// Playerとの距離に応じた補助移動
				//-----------------------------------
				float assistRate =
					std::clamp(
						(distance - 1.0f) / 3.0f,
						0.0f,
						1.0f
					);

				assistDistance = 0.02f * assistRate;
			}
		}

		//-----------------------------------
		// 踏み込み移動
		//-----------------------------------
		const float lungeDistance = 0.2f;
		const float lungeFrameCount =
			lungeEndFrame - lungeStartFrame;

		owner.m_nowPos +=
			forward *
			(lungeDistance / lungeFrameCount + assistDistance) *
			dt;
	}

	//---------------------------------------
	// 攻撃予知
	//---------------------------------------
	if (owner.m_preAttackActive)
	{
		owner.m_preAttackTimer += dt;

		owner.m_preAttackPos =
			owner.m_nowPos +
			Math::Vector3(0, 2.0f, 0);

		float progress =
			std::clamp(
				t / kPredictionEndTime,
				0.0f,
				1.0f
			);

		owner.m_preAttackAlpha =
			1.0f - progress;

		owner.m_preAttackScale =
			1.0f +
			(1.0f - owner.m_preAttackAlpha) * 0.5f;
	}

	//---------------------------------------
	// 攻撃予知終了
	//---------------------------------------
	if (t >= kPredictionEndTime && owner.m_preAttackActive)
	{
		owner.m_preAttackActive = false;

		auto player =
			owner.m_wpPlayer.lock();

		if (player)
		{
			// ジャスト回避成功
			if (player->m_justDodgeSuccess)
			{
				owner.StartSlow(2.0f);

				// 成功フラグをリセット
				player->m_justDodgeSuccess = false;
			}

			// 回避受付終了
			player->m_canDodge = false;
		}
	}

	//---------------------------------------
	// 攻撃判定
	//---------------------------------------
	if (t > kHitStartTime && t < kHitEndTime)
	{
		// 攻撃SE
		if (!owner.m_attackSEPlayed &&
			owner.GetTimeScale() >= 0.99f)
		{
			KdAudioManager::Instance().Play(
				"Asset/Sounds/SE/Attack.wav",
				SoundType::SE
			);

			owner.m_attackSEPlayed = true;
		}

		owner.DoAttackHitCheck(owner.m_attackDist,false);
	}

	//---------------------------------------
	// 攻撃終了
	//---------------------------------------
	if (owner.m_animator.IsAnimationEnd())
	{
		GoNextAttack(owner);
	}
}

void BossStateAttackBase::GoNextAttack(
	BossBase& owner
)
{
	//---------------------------------------
	// 次の攻撃番号
	//---------------------------------------
	owner.m_attackPatternIndex++;

	//---------------------------------------
	// コンボ終了
	//---------------------------------------
	if (
		owner.m_attackPatternIndex >=
		static_cast<int>(
			owner.m_attackPattern.size()
			)
		)
	{
		owner.m_isComboStarted = false;

		owner.stateMachine->ChangeState(
			std::make_unique<BossStateIdle>()
		);

		return;
	}

	//---------------------------------------
	// 次の攻撃へ直接移動
	//---------------------------------------
	ChangeToCurrentAttack(owner);
}

// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////
// 被弾ステート
// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////

void BossStateHit::Enter(BossBase& owner)
{
	// 被弾アニメーション再生
	owner.PlayAnimationAuto("Hit", false);
}

void BossStateHit::Update(BossBase& owner)
{
	// 被弾アニメーションが終了するまで待つ
	if (!owner.m_animator.IsAnimationEnd())
	{
		return;
	}

	// 被弾アニメーション終了後、待機状態へ
	owner.m_isComboStarted = false;
	owner.m_attackPatternIndex = 0;
	owner.m_attackPattern.clear();

	owner.stateMachine->ChangeState(
		std::make_unique<BossStateIdle>()
	);
}
