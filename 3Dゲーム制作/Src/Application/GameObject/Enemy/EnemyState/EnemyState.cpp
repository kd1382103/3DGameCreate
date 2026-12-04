#include"EnemyState.h"
#include <Application/GameObject/Enemy/EnemyBase.h>
#include <Application/GameObject/Player/Player/Player.h>
#include <Application/Scene/SceneManager.h>
#include <Application/main.h>

// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////
// 待機ステート
// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////

void EnemyBaseStateIdel::Enter(EnemyBase& owner)
{
	owner.PlayAnimationAuto("Idel");
}

void EnemyBaseStateIdel::Update(EnemyBase& owner)
{
	auto player = owner.m_wpPlayer.lock();
	if (!player) return;

	float dist = (player->GetPos() - owner.m_nowPos).Length();

	// プレイヤーが近づいたら移動へ
	if (dist < owner.detectRange)
	{
		owner.stateMachine->ChangeState(std::make_unique<EnemyBaseStateWalk>());
		return;
	}
}

// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////
// 歩行ステート
// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////

void EnemyBaseStateMove::Update(EnemyBase& owner)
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

	//==========================================================
	// ① Playerへ向かう基本の追跡方向
	//==========================================================
	Math::Vector3 dir =
		player->GetPos() - owner.m_nowPos;

	dir.y = 0.0f;

	if (dir.LengthSquared() < 0.0001f)
	{
		return;
	}

	dir.Normalize();

	//==========================================================
	// ② 敵同士の接近回避
	//==========================================================
	const float avoidStartDistance = 2.5f;
	const float avoidFullDistance = 1.5f;
	const float avoidStrength = 1.0f;

	Math::Vector3 avoidDir = Math::Vector3::Zero;

	// 自分が出現中・死亡中・ゲーム終了状態なら回避しない
	if (owner.IsResolving() ||
		owner.IsDying() ||
		owner.m_isGameEnd)
	{
		return;
	}

	for (auto& obj : SceneManager::Instance().GetObjList())
	{
		// 自分自身は除外
		if (obj.get() == &owner)
		{
			continue;
		}

		auto other =
			std::dynamic_pointer_cast<EnemyBase>(obj);

		if (!other)
		{
			continue;
		}

		// 出現中・死亡中・ゲーム終了状態の敵は除外
		if (other->IsResolving() ||
			other->IsDying() ||
			other->m_isGameEnd)
		{
			continue;
		}

		// 敵同士の水平距離と方向
		Math::Vector3 away =
			owner.m_nowPos - other->m_nowPos;

		away.y = 0.0f;

		float distance = away.Length();

		// 一定距離より遠ければ無視
		if (distance >= avoidStartDistance)
		{
			continue;
		}

		// 同じ位置にいる場合も方向を作る
		if (distance < 0.001f)
		{
			// 敵ごとに左右の回避方向を固定する
			Math::Vector3 right =
				owner.GetForward().Cross(
					Math::Vector3(0, 1, 0)
				);

			right.y = 0.0f;

			if (right.LengthSquared() < 0.0001f)
			{
				right = Math::Vector3(1, 0, 0);
			}
			else
			{
				right.Normalize();
			}

			away = right;
		}
		else
		{
			away /= distance;
		}

		// 2.5fから1.5fに近づくほど回避を強める
		float t =
			(avoidStartDistance - distance) /
			(avoidStartDistance - avoidFullDistance);

		t = std::clamp(t, 0.0f, 1.0f);

		// 近い敵ほど強く離れる
		avoidDir += away * t;
	}

	//==========================================================
	// ③ 追跡方向と回避方向を合成
	//==========================================================
	Math::Vector3 moveDir =
		dir + avoidDir * avoidStrength;

	moveDir.y = 0.0f;

	if (moveDir.LengthSquared() > 0.0001f)
	{
		moveDir.Normalize();
	}
	else
	{
		moveDir = dir;
	}

	//==========================================================
	// ④ 回転：合成した移動方向を向く
	//==========================================================
	{
		Math::Vector3 nowDir = owner.GetForward();
		nowDir.y = 0.0f;

		if (nowDir.LengthSquared() > 0.0001f)
		{
			nowDir.Normalize();

			float dot =
				std::clamp(
					nowDir.Dot(moveDir),
					-1.0f,
					1.0f
				);

			float angle = acos(dot);

			Math::Vector3 cross =
				nowDir.Cross(moveDir);

			if (cross.y < 0.0f)
			{
				angle = -angle;
			}

			float rotSpeed =
				DirectX::XMConvertToRadians(
					owner.m_rotationSpeedDeg
				) * dt;

			angle = std::clamp(
				angle,
				-rotSpeed,
				rotSpeed
			);

			owner.m_angleY += angle;
		}
	}

	//==========================================================
	// ⑤ 移動：Player追跡を継続
	//==========================================================
	owner.m_nowPos +=
		moveDir * owner.m_moveSpeed * dt;
}

// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////
// 歩きステート
// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////
void EnemyBaseStateWalk::Enter(EnemyBase& owner)
{
	owner.PlayAnimationAuto("Work");
}

void EnemyBaseStateWalk::Update(EnemyBase& owner)
{
	EnemyBaseStateMove::Update(owner);

	// 攻撃距離なら攻撃予知へ
	auto player = owner.m_wpPlayer.lock();
	if (!player) return;

	float dist = (player->GetPos() - owner.m_nowPos).Length();
	if (dist < owner.m_attackDist)
	{
		owner.stateMachine->ChangeState(std::make_unique<EnemyBaseStateAttack>());
		return;
	}
}


// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////
// 走りステート
// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////
void EnemyBaseStateDash::Enter(EnemyBase& owner)
{
	owner.PlayAnimationAuto("run");
}

void EnemyBaseStateDash::Update(EnemyBase& owner)
{
	EnemyBaseStateMove::Update(owner);
}


// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////
// 攻撃系ステート
// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// ///// /////
void EnemyBaseStateAttack::Enter(EnemyBase& owner)
{
	owner.m_isAttacking = true;

	//---------------------------------------
	// 攻撃アニメーション開始 & フラグリセット
	//---------------------------------------
	owner.PlayAnimationAuto("Attack1", false);
	owner.m_attackHitOnce = false;
	owner.m_attackSEPlayed = false;

	//---------------------------------------
	// 攻撃予知開始
	//---------------------------------------
	owner.m_preAttackActive = true;
	owner.m_preAttackAlpha = 1.0f;
	owner.m_preAttackTimer = 0.0f;
	owner.m_preAttackPos = owner.m_nowPos + Math::Vector3(0, 2.0f, 0);

	//---------------------------------------
	// 回避可能
	//---------------------------------------
	auto player = owner.m_wpPlayer.lock();

	if (player)
	{
		player->m_canDodge = true;
	}
}

void EnemyBaseStateAttack::Update(EnemyBase& owner)
{
	const float frameScale =
		Application::Instance().GetFPSController().GetFrameScale();

	const float dt =
		frameScale *
		SceneManager::Instance().GetTimeScale() *
		owner.GetTimeScale();

	float t = owner.m_animator.GetAnimeCurrentTime();

	//---------------------------------------
	// 攻撃時の踏み込み
	//---------------------------------------
	const float lungeStartFrame = 20.0f;
	const float lungeEndFrame = 30.0f;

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
				// 旋回後の正面方向を取得
				//-----------------------------------
				forward = owner.GetForward();
				forward.y = 0.0f;

				if (forward.LengthSquared() > 0.0001f)
				{
					forward.Normalize();
				}

				//-----------------------------------
				// Playerとの距離に応じて補助移動量を調整
				//-----------------------------------
				float assistRate =
					std::clamp((distance - 1.0f) / 3.0f, 0.0f, 1.0f);

				assistDistance = 0.02f * assistRate;
			}
		}

		//-----------------------------------
		// 踏み込み移動
		//-----------------------------------
		const float lungeDistance = 0.1f;
		const float lungeFrameCount =
			lungeEndFrame - lungeStartFrame;

		owner.m_nowPos +=
			forward *
			(lungeDistance / lungeFrameCount + assistDistance) *
			dt;
	}

	//---------------------------------------
	// 攻撃予知演出
	// フェイドイン → 維持 → フェイドアウト
	//---------------------------------------
	if (owner.m_preAttackActive)
	{
		owner.m_preAttackTimer += dt;

		// 敵の頭上に追従
		owner.m_preAttackPos =
			owner.m_nowPos + Math::Vector3(0, 2.0f, 0);

		//---------------------------------------
		// 演出時間（60FPS基準）
		//---------------------------------------
		const float fadeInTime = 10.0f;
		const float holdTime = 2.0f;
		const float fadeOutTime = 5.0f;

		const float totalTime =
			fadeInTime + holdTime + fadeOutTime;

		const float timer = owner.m_preAttackTimer;

		if (timer < fadeInTime)
		{
			// フェイドイン
			owner.m_preAttackAlpha =
				timer / fadeInTime;
		}
		else if (timer < fadeInTime + holdTime)
		{
			// 最大発光を維持
			owner.m_preAttackAlpha = 1.0f;
		}
		else if (timer < totalTime)
		{
			// フェイドアウト
			float progress =
				(timer - fadeInTime - holdTime) / fadeOutTime;

			owner.m_preAttackAlpha =
				1.0f - progress;
		}
		else
		{
			// 演出終了
			owner.m_preAttackActive = false;
			owner.m_preAttackAlpha = 0.0f;
			owner.m_preAttackTimer = 0.0f;
		}

		//---------------------------------------
		// Alphaに合わせて拡大
		//---------------------------------------
		owner.m_preAttackScale =
			0.9f + owner.m_preAttackAlpha * 0.2f;
	}

	//---------------------------------------
	// ダメージ判定直前で予知終了
	//---------------------------------------
	if (t >= 30.0f && owner.m_preAttackActive)
	{
		owner.m_preAttackActive = false;

		auto player = owner.m_wpPlayer.lock();
		if (player)
		{
			player->m_canDodge = false;
		}
	}

	//---------------------------------------
	// 攻撃判定
	//---------------------------------------
	if (t > 30.0f && t < 35.0f)
	{
		//-----------------------------------
		// 攻撃SE
		//-----------------------------------
		if (!owner.m_attackSEPlayed)
		{
			if (SceneManager::Instance().GetTimeScale() >= 0.99f)
			{
				owner.m_attackSound =
					KdAudioManager::Instance().Play(
						"Asset/Sounds/SE/Attack.wav",
						SoundType::SE
					);
				owner.m_attackSEPlayed = true;
			}
		}		
		owner.DoAttackHitCheck(owner.m_attackDist,true);
	}

	//==============================
	// 攻撃終了
	//==============================
	if (owner.m_animator.IsAnimationEnd())
	{
		owner.m_isAttacking = false;

		owner.StopAttackSound();
		
		//========================================
		// チュートリアル攻撃の場合
		//========================================
		if (owner.m_isTutorialAttack)
		{
			auto player = owner.m_wpPlayer.lock();

			if (player)
			{
				// 回避成功
				if (player->m_justDodgeSuccess)
				{
					owner.m_tutorialAttackFinished = true;
					owner.m_isTutorialAttack = false;

					player->m_canDodge = false;

					owner.stateMachine->ChangeState(
						std::make_unique<EnemyBaseStateIdel>()
					);

					return;
				}
			}

			//---------------------------------------
			// 回避失敗
			// → もう一度Attack1
			//---------------------------------------
			owner.stateMachine->ChangeState(
				std::make_unique<EnemyBaseStateAttack>()
			);

			return;
		}

		//========================================
		// 通常敵
		//========================================
		owner.stateMachine->ChangeState(
			std::make_unique<EnemyBaseStateIdel>()
		);
	}
};

//==============================================================
// 被弾
//==============================================================
void EnemyStateHit::Enter(EnemyBase& owner)
{
	owner.PlayAnimationAuto("Hit", false);
}

void EnemyStateHit::Update(EnemyBase& owner)
{
	if (!owner.m_animator.IsAnimationEnd())
	{
		return;
	}

	//==========================================================
	// 回避チュートリアル中
	//==========================================================
	if (owner.m_isTutorialAttack)
	{
		auto player = owner.m_wpPlayer.lock();

		// 回避成功済みなら待機へ
		if (player && player->m_justDodgeSuccess)
		{
			owner.m_tutorialAttackFinished = true;
			owner.m_isTutorialAttack = false;

			player->m_canDodge = false;

			owner.stateMachine->ChangeState(
				std::make_unique<EnemyBaseStateIdel>()
			);

			return;
		}

		// 回避失敗なら再攻撃
		owner.stateMachine->ChangeState(
			std::make_unique<EnemyBaseStateAttack>()
		);

		return;
	}

	//==========================================================
	// 通常時
	//==========================================================
	owner.stateMachine->ChangeState(
		std::make_unique<EnemyBaseStateIdel>()
	);
}