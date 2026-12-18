#include "CharacterBase.h"

#include <Application/GameObject/Camera/CameraBase.h>
#include <Application/GameObject/Player/Player/Player.h>
#include <Application/GameObject/UI/HPGauge/HPGauge.h>
#include <Application/GameObject/UI/FontText/FontText.h>
#include <Application/GameObject/Effect/EffectManager.h>
#include <Application/GameObject/Effect/EffectType/EffectType.h>
#include <Application/Scene/SceneManager.h>
#include <Application/main.h>
#include <Application/Scene/GameScene/GameScene.h>

//==============================================================
// アニメーション
//==============================================================

void CharacterBase::PlayAnimationAuto(
	const std::string& animName,
	bool loop)
{
	if (!m_model) return;

	auto anim = m_model->GetAnimation(animName);

	if (anim)
	{
		m_animator.SetAnimation(anim, loop);
	}
}

//==============================================================
// 共通UI初期化・表示
//==============================================================
void CharacterBase::InitCommonUI()
{
	// HPゲージ
	m_hpGauge = std::make_shared<HPGauge>();
	m_hpGauge->Init();
	m_hpGauge->SetMode(HPGauge::GaugeMode::World);

	// 3D空間上に出すUI
	m_preAttackPoly = std::make_shared<KdSquarePolygon>();
	m_lockOnIcon = std::make_shared<KdSquarePolygon>();

	SetupWorldPolygon(
		*m_preAttackPoly,
		"Asset/Textures/Effect/PreAttack.png",
		1.0f
	);

	SetupWorldPolygon(
		*m_lockOnIcon,
		"Asset/Textures/Effect/LookOn.png",
		0.8f
	);
}

// HPゲージ表示
void CharacterBase::SetHPGaugeVisible(bool visible)
{
	if (m_hpGauge)
	{
		m_hpGauge->SetVisible(visible);
	}
}



//==============================================================
// 深度マップ描画
//==============================================================
void CharacterBase::GenerateDepthMapFromLight()
{
	if (!m_model) return;

	//==========================================================
	// 視錐台カリング（影）
	//==========================================================
	if (!m_isDying && !IsInCameraView())
	{
		return;
	}

	KdShaderManager::Instance()
		.m_StandardShader.DrawModel(
			*m_model,
			m_mWorld
		);
}

//==============================================================
// ワールド行列・UI位置更新
//==============================================================
void CharacterBase::UpdateWorldMatrixAndUI()
{
	UpdateWorldMatrix();

	//==========================================================
	// 攻撃予知アイコン位置更新
	//==========================================================
	if (m_model)
	{
		const auto* headNode =
			m_model->FindNode("head");

		if (headNode)
		{
			Math::Vector3 headPos =
				Math::Vector3::Transform(
					Math::Vector3::Zero,
					headNode->m_worldTransform * m_mWorld
				);

			headPos.y += 0.2f;

			m_preAttackPos = headPos;
		}
		else
		{
			// Headノードがない場合は従来の位置
			m_preAttackPos =
				m_mWorld.Translation() +
				Math::Vector3(0, 1.8f, 0);
		}
	}

	//==========================================================
	// HPゲージ位置更新
	//==========================================================
	if (m_hpGauge)
	{
		Math::Vector3 worldPos =
			m_mWorld.Translation();

		m_hpGauge->SetWorldPos(
			worldPos + Math::Vector3(0, 2.0f, 0)
		);
	}

	//==========================================================
	// ロックオン位置更新
	//==========================================================
	m_lockOnPos =
		m_nowPos + Math::Vector3(0, 1.0f, 0);
}

//==============================================================
// ワールド行列更新
//==============================================================
void CharacterBase::UpdateWorldMatrix()
{
	Math::Matrix rotMat =
		Math::Matrix::CreateRotationY(m_angleY);

	Math::Matrix transMat =
		Math::Matrix::CreateTranslation(m_nowPos);

	m_mWorld = rotMat * transMat;
}

//==========================================================
// 地面判定
//==========================================================
void CharacterBase::GroundCollisionCheck()
{
	Math::Vector3 groundPos = m_nowPos;
	groundPos.y += 0.2f;

	Math::Vector3 rayDir = Math::Vector3(0, -1, 0);
	float rayRange = 0.2f + m_gravity;

	KdCollider::RayInfo rayInfo;
	rayInfo.m_pos = groundPos;
	rayInfo.m_dir = rayDir;
	rayInfo.m_range = rayRange;
	rayInfo.m_type = KdCollider::TypeGround;

	std::list<KdCollider::CollisionResult> results;

	for (auto& obj : SceneManager::Instance().GetObjList())
	{
		obj->Intersects(rayInfo, &results);
	}

	float maxOverlap = 0.0f;
	Math::Vector3 hitPos;

	for (auto& result : results)
	{
		if (maxOverlap < result.m_overlapDistance)
		{
			maxOverlap = result.m_overlapDistance;
			hitPos = result.m_hitPos;
		}
	}

	if (maxOverlap > 0.0f)
	{
		m_nowPos.y = hitPos.y;
		m_gravity = 0.0f;
	}
}

//==========================================================
// 壁判定
//==========================================================
void CharacterBase::WallCollisionCheck()
{
	float maxOverlap = 0.0f;
	Math::Vector3 bestDir = Math::Vector3::Zero;
	bool hit = false;

	KdCollider::CapsuleInfo capsule;
	capsule.m_type = KdCollider::TypeBump;
	capsule.m_radius = 0.3f;

	capsule.m_start =
		m_nowPos + Math::Vector3(0, 0.5f, 0);

	capsule.m_end =
		m_nowPos + Math::Vector3(0, 1.5f, 0);

	capsule.m_ownerWorld = m_mWorld;

	std::list<KdCollider::CollisionResult> retCapsuleList;

	for (auto& obj : SceneManager::Instance().GetObjList())
	{
		obj->Intersects(
			capsule,
			&retCapsuleList
		);
	}

	for (auto& ret : retCapsuleList)
	{
		if (ret.m_overlapDistance > maxOverlap)
		{
			maxOverlap = ret.m_overlapDistance;

			Math::Vector3 dir = ret.m_hitNDir;
			dir.y = 0;

			if (dir.LengthSquared() > 0.00001f)
			{
				dir.Normalize();
			}
			else
			{
				Math::Vector3 fallback = ret.m_hitDir;
				fallback.y = 0;
				fallback.Normalize();

				dir = fallback;
			}

			bestDir = dir;
			hit = true;
		}
	}

	if (hit)
	{
		m_nowPos += bestDir * (maxOverlap * 0.9f);
	}
}

//==========================================================
// ノックバック移動（障害物に当たったら壁沿いに滑る）
//==========================================================
void CharacterBase::NockBackCheck()
{
	if (m_hasPendingKnockBack)
	{
		Math::Vector3 move = m_knockBackMove;
		move.y = 0.0f;

		m_knockBackMove = Math::Vector3::Zero;
		m_hasPendingKnockBack = false;

		if (move.LengthSquared() > 0.00001f)
		{
			//==================================================
			// 指定位置で壁に当たるか調べる
			//=================================================
			//ラムダ式を使って、壁に当たるかどうかを判定する関数を作る
			//また、この場所でしか使わないので、関数定義せずにラムダ式を使う

			auto CheckWall =
				[&](const Math::Vector3& pos,
					Math::Vector3& hitNormal) -> bool
				{
					KdCollider::CapsuleInfo capsule;

					capsule.m_type = KdCollider::TypeBump;
					capsule.m_radius = 0.3f;
					capsule.m_start = pos + Math::Vector3(0, 0.5f, 0);
					capsule.m_end = pos + Math::Vector3(0, 1.5f, 0);

					Math::Matrix rotMat =
						Math::Matrix::CreateRotationY(m_angleY);

					Math::Matrix transMat =
						Math::Matrix::CreateTranslation(pos);

					capsule.m_ownerWorld = rotMat * transMat;

					std::list<KdCollider::CollisionResult> results;

					for (auto& obj : SceneManager::Instance().GetObjList())
					{
						// 自分自身は判定しない
						if (obj.get() == this) continue;

						obj->Intersects(capsule, &results);
					}

					float maxOverlap = 0.0f;
					hitNormal = Math::Vector3::Zero;

					for (auto& ret : results)
					{
						if (ret.m_overlapDistance <= 0.0001f)
						{
							continue;
						}

						Math::Vector3 normal = ret.m_hitNDir;
						normal.y = 0.0f;

						if (normal.LengthSquared() < 0.00001f)
						{
							continue;
						}

						normal.Normalize();

						if (ret.m_overlapDistance > maxOverlap)
						{
							maxOverlap = ret.m_overlapDistance;
							hitNormal = normal;
						}
					}

					return maxOverlap > 0.0001f;
				};

			//==================================================
			// ノックバック移動を細かく分割する
			//==================================================
			const float stepLength = 0.05f;

			float moveLength = move.Length();

			int stepCount = static_cast<int>(
				std::ceil(moveLength / stepLength));

			// 1回あたりの移動量
			Math::Vector3 stepMove =
				move / static_cast<float>(stepCount);

			//==================================================
			// 分割した移動を1回ずつ処理
			//==================================================
			for (int i = 0; i < stepCount; i++)
			{
				Math::Vector3 nextPos = m_nowPos + stepMove;

				Math::Vector3 wallNormal = Math::Vector3::Zero;

				//----------------------------------------------
				// まず通常のノックバック方向へ移動できるか確認
				//----------------------------------------------
				if (!CheckWall(nextPos, wallNormal))
				{
					// 壁に当たらなければ、この分だけ移動
					m_nowPos = nextPos;
				}
				else
				{
					//------------------------------------------
					// 壁に垂直な移動成分を除去し、壁沿いに滑らせる
					//------------------------------------------
					Math::Vector3 slideMove =
						stepMove - wallNormal * stepMove.Dot(wallNormal);

					slideMove.y = 0.0f;

					//------------------------------------------
					// 壁に正面から当たった場合は横方向を選ぶ
					//------------------------------------------
					if (slideMove.LengthSquared() < 0.00001f)
					{
						slideMove = GetRight();

						slideMove.y = 0.0f;

						if (slideMove.LengthSquared() > 0.00001f)
						{
							slideMove.Normalize();

							// 1ステップ分だけ横へ移動
							slideMove *= stepMove.Length();
						}
					}
					else
					{
						slideMove.Normalize();

						// 1ステップ分の移動量にする
						slideMove *= stepMove.Length();
					}

					//------------------------------------------
					// 壁沿いの移動先を確認
					//------------------------------------------
					Math::Vector3 slideNormal = Math::Vector3::Zero;

					if (!CheckWall(m_nowPos + slideMove, slideNormal))
					{
						m_nowPos += slideMove;
					}
					else
					{
						//--------------------------------------
						// 反対方向も試す
						//--------------------------------------
						Math::Vector3 reverseMove = -slideMove;

						if (!CheckWall(m_nowPos + reverseMove, slideNormal))
						{
							m_nowPos += reverseMove;
						}
						else
						{
							// 両方向が塞がれている場合は停止
							break;
						}
					}
				}
			}
		}
	}
}

//==============================================================
// 視野角カリング
//==============================================================
bool CharacterBase::IsInCameraView() const
{
	auto cam = m_wpCamera.lock();

	if (!cam)
	{
		return true;
	}

	Math::Vector3 center =
		m_nowPos + Math::Vector3(0, 1.0f, 0);

	return cam->IsInCameraView(center, 2.0f);
}

//==============================================================
// スロー・重力の共通更新
//==============================================================
void CharacterBase::UpdateSlowAndGravity(float dt)
{
	//========================================
	// スロー更新
	//========================================
	UpdateSlowTimer(
		m_isSlow,
		m_slowTimer,
		Application::Instance().GetDeltaTime()
	);

	UpdateGravity(dt);
}

void CharacterBase::UpdateGravity(float dt)
{
	//========================================
	// 重力
	//========================================
	ApplyGravity(
		m_gravity,
		m_nowPos,
		dt
	);
}

//==============================================================
// ダメージ共通部分(HP更新、フライテキスト、Hitエフェクト描画)（敵用）
//==============================================================

void CharacterBase::CommonDamage(float dmg)
{
	CommonDamage(
		dmg,
		m_hp,
		(float)m_hpMax,
		m_hpGauge.get()
	);
}

//==============================================================
// ダメージ共通部分
// HP・ゲージを指定して共通処理(player用)
//==============================================================
float CharacterBase::CommonDamage(
	float dmg,
	float& hp,
	float hpMax,
	HPGauge* hpGauge
)
{
	//======================================
	// ダメージ表示
	//======================================
	auto fly = std::make_shared<FontText>();

	fly->Init(
		m_nowPos + Math::Vector3(0, 2.0f, 0),
		(int)dmg
	);

	fly->SetCamera(m_wpCamera.lock());

	SceneManager::Instance().AddObject(fly);

	//====================================================
	// 被弾エフェクト
	//====================================================
	Math::Vector3 hitEffectPos =
		m_nowPos + Math::Vector3(0, 1.0f, 0);

	if (auto cam = m_wpCamera.lock())
	{
		Math::Vector3 camForward = cam->GetCameraDir();
		camForward.y = 0.0f;

		if (camForward.LengthSquared() > 0.0001f)
		{
			camForward.Normalize();
			hitEffectPos -= camForward * 0.5f;
		}
	}

	EffectManager::Instance().Play(
		EffectType::Hit,
		hitEffectPos
	);

	//==========================================
	// HP更新
	//==========================================
	float before = hp;

	float after = std::max(
		0.0f,
		before - dmg
	);

	if (hpGauge)
	{
		hpGauge->OnDamage(before, after);
		hpGauge->SetGauge(after, hpMax);
	}

	hp = after;

	//==========================================
	// 攻撃予知解除
	//==========================================
	m_preAttackActive = false;
	m_preAttackAlpha = 0.0f;
	m_preAttackTimer = 0.0f;

	// 実際に減ったHPを返す
	return before - after;
}


//==============================================================
// 予知・ロックオンUIの描画
//==============================================================
void CharacterBase::DrawWorldUI()
{
	// 設定画面中は敵UIをすべて非表示
	if (m_pGameScene && m_pGameScene->IsSettingOpen())
	{
		return;
	}

	// HPゲージ
	if (m_hpGauge)
	{
		m_hpGauge->DrawSprite();
	}

	// カメラ取得
	auto cam = m_wpCamera.lock();
	if (!cam) return;

	//==========================================================
	// 攻撃予知アイコン
	//==========================================================
	if (m_preAttackActive && m_preAttackPoly)
	{
		Math::Vector3 camForward = cam->GetCameraDir();
		Math::Vector3 toBoss = m_preAttackPos - cam->GetCameraPos();
		toBoss.Normalize();

		float dot = camForward.Dot(toBoss);

		if (dot < 0.0f) { return; }

		Math::Vector2 screen = cam->WorldToScreen(m_preAttackPos);

		float scale = m_preAttackScale;

		float w = 128.0f * scale;
		float h = 128.0f * scale;

		float x = screen.x - w * 0.5f;

		float y = screen.y - h * 0.5f;

		auto& sprite = KdShaderManager::Instance().m_spriteShader;

		Math::Color color =
		{
			1, 1, 1,
			m_preAttackAlpha
		};

		sprite.DrawTex(
			m_preAttackPoly
			->GetMaterial()
			->m_baseColorTex.get(),
			x,
			y,
			w,
			h,
			nullptr,
			&color,
			{ 0, 0 }
		);
	}

	//==========================================================
	// ロックオンアイコン
	//==========================================================
	if (m_lockOnActive && m_lockOnIcon)
	{
		Math::Vector3 camForward = cam->GetCameraDir();
		Math::Vector3 toBoss = m_lockOnPos - cam->GetCameraPos();
		toBoss.Normalize();

		float dot = camForward.Dot(toBoss);

		if (dot < 0.0f) { return; }

		Math::Vector2 screen = cam->WorldToScreen(m_lockOnPos);

		float scale = m_lockOnScale;
		float iconWidth = 64.0f * scale;
		float iconHeight = 64.0f * scale;
		float x = screen.x - iconWidth * 0.5f;
		float y = screen.y - iconHeight * 0.5f;
		auto& sprite = KdShaderManager::Instance().m_spriteShader;

		Math::Color color = { 1, 1, 1, 1 };

		sprite.DrawTex(
			m_lockOnIcon
			->GetMaterial()
			->m_baseColorTex.get(),
			x,
			y,
			iconWidth,
			iconHeight,
			nullptr,
			&color,
			{ 0, 0 }
		);
	}
}

void CharacterBase::UpdateHPGauge()
{
	if (!m_hpGauge) return;

	// カメラ
	if (auto cam = m_wpCamera.lock())
	{
		m_hpGauge->SetCamera(cam);
	}

	// 距離によるスケール
	float scale = 1.0f;

	if (auto player = m_wpPlayer.lock())
	{
		float dist =
			(player->GetPos() - m_nowPos).Length();

		const float minDist = 3.0f;
		const float maxDist = 15.0f;

		float t =
			(dist - minDist) /
			(maxDist - minDist);

		t = std::clamp(t, 0.0f, 1.0f);

		scale = 1.0f - t * 0.6f;
	}

	m_hpGauge->SetScale(scale);
	m_hpGauge->SetGauge(m_hp, m_hpMax);
}

void CharacterBase::StartResolveCommon()
{
	m_isResolving = true;
	m_resolveTimer = 0.0f;
	m_resolveDissolve = 1.0f;

	m_preAttackActive = false;
	m_lockOnActive = false;

	PlayAnimationAuto("Idel", true);
}

void CharacterBase::UpdateResolveCommon(float frameScale)
{
	m_resolveTimer += frameScale;

	float t =
		m_resolveTimer /
		m_resolveDuration;

	t = std::clamp(t, 0.0f, 1.0f);

	// 滑らかなディゾルブ
	m_resolveDissolve = 1.0f - t;

	// 完了
	if (m_resolveTimer >= m_resolveDuration)
	{
		m_resolveTimer = m_resolveDuration;
		m_resolveDissolve = 0.0f;

		m_isResolving = false;
	}
}

//---------------------------------------
// モデル描画共通部分
//---------------------------------------
void CharacterBase::DrawModelCommon(
	bool isDying,
	bool isResolving,
	float dissolve,
	const float* edgeRange,
	const Math::Vector3* emissive
)
{
	if (!m_model)
	{
		return;
	}

	// 視錐台カリング
	if (!isDying && !IsInCameraView())
	{
		return;
	}

	// 死亡・出現演出
	if (isDying || isResolving)
	{
		KdShaderManager::Instance()
			.m_StandardShader.SetDissolve(
				dissolve,
				edgeRange,
				emissive
			);
	}

	// モデル描画
	KdShaderManager::Instance()
		.m_StandardShader.DrawModel(
			*m_model,
			m_mWorld,
			{ 1.0f, 1.0f, 1.0f, 1.0f }
		);
}

//==============================================================
// ヒットストップ更新
// true：ヒットストップ継続中
// false：ヒットストップ終了、または未発生
//==============================================================
bool CharacterBase::UpdateHitStop(float dt)
{
	if (m_hitStopTimer <= 0.0f)
	{
		return false;
	}

	m_hitStopTimer -= dt;

	if (m_hitStopTimer > 0.0f)
	{
		return true;
	}

	m_hitStopTimer = 0.0f;

	return false;
}

//==============================================================
// 死亡開始共通処理
//==============================================================
void CharacterBase::BeginDeathCommon()
{
	m_isDying = true;

	//---------------------------------------
	// 攻撃関連
	//---------------------------------------
	m_isAttacking = false;
	m_attackHitOnce = false;
	m_attackSEPlayed = false;

	//---------------------------------------
	// スロー解除
	//---------------------------------------
	m_isSlow = false;
	m_slowTimer = 0.0f;

	//---------------------------------------
	// 攻撃予知解除
	//---------------------------------------
	m_preAttackActive = false;
	m_preAttackAlpha = 0.0f;
	m_preAttackTimer = 0.0f;

	//---------------------------------------
	// プレイヤーのジャスト回避受付を終了
	//---------------------------------------
	if (auto player = m_wpPlayer.lock())
	{
		player->m_canDodge = false;
	}

	//---------------------------------------
	// ロックオン解除
	//---------------------------------------
	m_lockOnActive = false;

	//---------------------------------------
	// HPゲージ非表示
	//---------------------------------------
	SetHPGaugeVisible(false);

	//---------------------------------------
	// 死亡アニメーション
	//---------------------------------------
	PlayAnimationAuto("Death", false);
}

//==============================================================
// 攻撃判定
//==============================================================
void CharacterBase::DoAttackHitCheck(float range, bool checkHitStop)
{
	// ヒットストップ中は攻撃判定を行わない
	if (checkHitStop && m_hitStopTimer > 0.0f)
	{
		return;
	}

	if (m_attackHitOnce) return;

	auto player = m_wpPlayer.lock();
	if (!player) return;

	if (player->m_isInvincible) return;

	// Playerへの方向
	Math::Vector3 toPlayer =
		player->GetPos() - m_nowPos;

	toPlayer.y = 0.0f;

	float dist = toPlayer.Length();

	if (dist > range) return;
	if (dist < 0.0001f) return;

	toPlayer.Normalize();

	// 正面ベクトル
	Math::Vector3 forward = GetForward();
	forward.y = 0.0f;

	if (forward.LengthSquared() < 0.0001f) return;

	forward.Normalize();

	// 正面判定
	float dot = std::clamp(
		forward.Dot(toPlayer),
		-1.0f,
		1.0f
	);

	float angle = std::acos(dot);

	// 正面90度以内なら攻撃ヒット
	if (angle > DirectX::XMConvertToRadians(90.0f))
	{
		return;
	}

	player->Damage(m_attackDamage, false, false, 1.0f);

	m_attackHitOnce = true;
}

void CharacterBase::DrawSprite()
{
	DrawWorldUI();
}