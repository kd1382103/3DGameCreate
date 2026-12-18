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

	// 出現中・死亡中・ゲーム終了状態なら移動しない
	if (owner.IsResolving() ||
		owner.IsDying() ||
		owner.m_isGameEnd)
	{
		return;
	}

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
	// ② 正面・左右の障害物検知
	//==========================================================

	// レイの長さ
	const float rayRange = 1.5f;

	// 左右のレイの角度
	const float rayAngle =
		DirectX::XMConvertToRadians(45.0f);

	// レイの始点（3方向共通）
	Math::Vector3 rayPos = owner.m_nowPos;
	rayPos.y += 0.8f;

	// レイの方向を回転させる
	auto RotateDirection =
		[](const Math::Vector3& direction, float angle)
		{
			Math::Vector3 result;

			float s = sinf(angle);
			float c = cosf(angle);

			result.x = direction.x * c - direction.z * s;
			result.y = 0.0f;
			result.z = direction.x * s + direction.z * c;

			result.Normalize();

			return result;
		};

	// レイが障害物に当たったか調べる
	auto IsHitObstacle =
		[&](const Math::Vector3& rayDir)
		{
			KdCollider::RayInfo rayInfo;

			rayInfo.m_pos = rayPos;
			rayInfo.m_dir = rayDir;
			rayInfo.m_range = rayRange;
			rayInfo.m_type = KdCollider::TypeBump;

			std::list<KdCollider::CollisionResult> results;

			for (auto& obj : SceneManager::Instance().GetObjList())
			{
				if (obj.get() == &owner) continue;

				obj->Intersects(rayInfo, &results);
			}

			return !results.empty();
		};

	// 正面・左右の方向
	Math::Vector3 forwardDir = dir;
	Math::Vector3 leftDir =
		RotateDirection(dir, -rayAngle);
	Math::Vector3 rightDir =
		RotateDirection(dir, rayAngle);

	// 3方向の衝突判定
	bool hitForward = IsHitObstacle(forwardDir);
	bool hitLeft = IsHitObstacle(leftDir);
	bool hitRight = IsHitObstacle(rightDir);

	//==========================================================
	// ③ 障害物回避方向の決定
	//==========================================================

	// 新しく回避を開始する敵に左右を交互に割り当てる
	static int nextAvoidDirection = -1;

	Math::Vector3 moveDir = dir;

	if (hitForward)
	{
		// 回避開始時だけ方向を決定
		if (!owner.m_isAvoidingObstacle)
		{
			if (!hitLeft && hitRight)
			{
				// 左だけ通れる
				owner.m_obstacleAvoidDirection = -1;
			}
			else if (hitLeft && !hitRight)
			{
				// 右だけ通れる
				owner.m_obstacleAvoidDirection = 1;
			}
			else if (!hitLeft && !hitRight)
			{
				// 両方通れる場合は敵ごとに交互に選択
				owner.m_obstacleAvoidDirection =
					nextAvoidDirection;

				nextAvoidDirection *= -1;
			}
			else
			{
				// 左右とも塞がっている
				owner.m_obstacleAvoidDirection = 0;
			}

			if (owner.m_obstacleAvoidDirection != 0)
			{
				// 回避方向を保存
				owner.m_obstacleAvoidMoveDir =
					owner.m_obstacleAvoidDirection < 0
					? leftDir
					: rightDir;

				owner.m_isAvoidingObstacle = true;
			}
		}
	}
	else
	{
		// 正面が通れるようになったら回避終了
		owner.m_isAvoidingObstacle = false;
		owner.m_obstacleAvoidDirection = 0;
		owner.m_obstacleAvoidMoveDir =
			Math::Vector3::Zero;
	}

	// 回避中は保存した方向を維持
	if (owner.m_isAvoidingObstacle)
	{
		moveDir = owner.m_obstacleAvoidMoveDir;
	}

	//==========================================================
	// ④ 敵同士の接近回避
	//==========================================================
	const float avoidStartDistance = 2.5f;
	const float avoidFullDistance = 1.5f;

	Math::Vector3 avoidDir = Math::Vector3::Zero;

	for (auto& obj : SceneManager::Instance().GetObjList())
	{
		if (obj.get() == &owner) continue;

		auto other =
			std::dynamic_pointer_cast<EnemyBase>(obj);

		if (!other) continue;

		if (other->IsResolving() ||
			other->IsDying() ||
			other->m_isGameEnd)
		{
			continue;
		}

		Math::Vector3 away =
			owner.m_nowPos - other->m_nowPos;

		away.y = 0.0f;

		float distance = away.Length();

		if (distance >= avoidStartDistance)
		{
			continue;
		}

		if (distance < 0.001f)
		{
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

		float t =
			(avoidStartDistance - distance) /
			(avoidStartDistance - avoidFullDistance);

		t = std::clamp(t, 0.0f, 1.0f);

		avoidDir += away * t;
	}

	// 追跡・障害物回避と敵同士の回避を合成
	moveDir += avoidDir;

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
	// ⑤ 回転：移動方向を向く
	//==========================================================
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

	//==========================================================
	// ⑥ 移動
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