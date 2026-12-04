#include "GameScene.h"
#include"../SceneManager.h"

#include<Application/GameObject/Player/Player/Player.h>
#include <Application/GameObject/Player/PlayerState/PlayerState.h>

#include<Application/GameObject/Enemy/Enemy1/Enemy1.h>
#include<Application/GameObject/Enemy/Enemy2/Enemy2.h>
#include<Application/GameObject/Enemy/Enemy3/Enemy3.h>
#include<Application/GameObject/Enemy/Enemy4/Enemy4.h>
#include<Application/GameObject/Enemy/Enemy5/Enemy5.h>
#include <Application/GameObject/Enemy/EnemyBase.h>
#include<Application/GameObject/Boss/Boss/Boss.h>
#include<Application/GameObject/Enemy/TutorialEnemy/TutorialEnemy.h>

#include<Application/GameObject/Stages/Stage/Stage.h>
#include<Application/GameObject/Stages/Sky/Sky.h>

#include <Application/GameObject/UI/PlaeyrUI/SkillGauge/SkillGauge.h>
#include <Application/GameObject/UI/HPGauge/HPGauge.h>

#include <Application/GameObject/UI/FontText/FontText.h>
#include <Application/GameObject/UI/BattolPin/BattlePin.h>
#include <Application/GameObject/UI/GameClearBotton/GameClearButton.h>
#include <Application/GameObject/UI/SettingIcon/SettingIcon.h>
#include <Application/GameObject/UI/SettingUI/SettingUI.h>
#include <Application/GameObject/UI/PlaeyrUI/UIBackground/UIBackground.h>

#include <Application/GameObject/Effect/EffectManager.h>

#include <Application/GameObject/Effect/SwordTrail/SwordTrail.h>

#include <Application/GameObject/Camera/TPSCamera/TPSCamera.h>
#include <Application/GameObject/Camera/CameraBase.h>

#include <Application/Manager/TimeManager/TimeManager.h>
#include <Application/Manager/ScoreManager/ScoreManager.h>

#include <Application/GameObject/ScreenFade/ScreenFade.h>
#include <Application/GameObject/UI/ResultUI/ResultUI.h>

#include <Application/main.h>

void GameScene::Event()
{
	//=======================================
	// コーンライト更新
	// リザルト時は動的カリングを止めて全ライトを毎フレーム更新
	//=======================================
	if (m_stage)
	{
		if (m_gamePhase == GamePhase::Clear ||
			m_resultSequence != ResultSequence::None)
		{
			m_stage->UpdateAllConeLights();
		}
		else if (m_player)
		{
			m_stage->UpdateConeLights(m_player->GetPos());
		}
	}
	//=======================================
	// ゲーム開始演出
	//=======================================
	if (!m_startLandingFinished)
	{
		if (m_player &&
			m_player->stateMachine->IsCurrent<PlayerStateLanding>())
		{
			if (m_player->m_animator.IsAnimationEnd())
			{
				m_startLandingFinished = true;
			}
		}

		return;
	}

	//=======================================
	// BattlePinへプレイヤー位置を渡す
	//=======================================
	if (m_battlePin && m_player)
	{
		m_battlePin->SetPlayerPos(
			m_player->GetPos()
		);
	}

	//=======================================
	// ゲーム終了後
	//=======================================
	if (m_gamePhase == GamePhase::Clear ||
		m_gamePhase == GamePhase::GameOver)
	{
		// タイトルに戻るボタンの処理だけ継続
		UpdateGameEnd();
		return;
	}

	//=======================================
	// デバッグ
	//=======================================
	if (
		(GetAsyncKeyState(VK_F1) & 0x8000) ||
		(GetAsyncKeyState(VK_F2) & 0x8000) ||
		(GetAsyncKeyState(VK_F3) & 0x8000) ||
		(GetAsyncKeyState(VK_F4) & 0x8000) ||
		(GetAsyncKeyState(VK_F5) & 0x8000) ||
		(GetAsyncKeyState(VK_F6) & 0x8000)
		)
	{
		UpdateDebug();
	}

	//=======================================
	// 音量
	//=======================================
	UpdateAudioVolume();

	//=======================================
	// 設定画面
	//=======================================
	UpdateSetting();

	//=======================================
	// ゲーム進行
	//=======================================
	UpdateGameFlow();
}

void GameScene::Init()
{
	BaseScene::Init();

	//=======================================
   // 時間・スコア管理
   //=======================================
	m_timeManager = std::make_shared<TimeManager>();
	m_timeManager->Init();

	m_scoreManager = std::make_shared<ScoreManager>();
	m_scoreManager->Init();

	//	CURSORINFO ・・・ WindowsAPIの構造体で、カーソルの情報を取得するために使用される。
	//	CURSORINFO構造体には、カーソルの状態や位置などの情報が含まれてる。
	
	//情報を受け取る箱の作成・取得
	CURSORINFO ci = { sizeof(CURSORINFO) };
	GetCursorInfo(&ci);

	//カーソルが表示されているかどうか
	if (ci.flags & CURSOR_SHOWING)
	{
		ShowCursor(FALSE);
	}

	//カーソルの移動範囲制限を解除
	ClipCursor(nullptr);

	InitSetting();
	InitAudio();
	InitStage();
	InitLights();
	InitSky();
	InitCamera();
	InitPlayer();
	SpawnBattleEnemies();//チュートリアルの敵を生成するためにInitでも呼ぶ
	InitUI();
	InitBattleStartPin();

	//---------------------------------------
	// TAB設定アイコン
	//---------------------------------------
	m_settingIcon = std::make_shared<SettingIcon>();

	m_settingIcon->Init();

	AddObject(m_settingIcon);

	//=======================================
	// 剣の軌跡
	//=======================================
	auto swordTrail = std::make_shared<SwordTrail>();
	swordTrail->Init();
	swordTrail->SetPlayer(m_player);
	AddObject(swordTrail);

	//=======================================
	// 環境光
	//=======================================
	KdShaderManager::Instance().WorkAmbientController().SetAmbientLight({0.5,0.5,0.5,0.5f});

	//=======================================
	// 平行光
	//=======================================
	KdShaderManager::Instance().WorkAmbientController().SetDirLight({ 1, -1, 1 }, { 0.5f, 0.5f, 0.5f });

	//=======================================
	// リザルト用フェード
	//=======================================
	m_screenFade = std::make_shared<ScreenFade>();
	m_screenFade->Init();

	AddObject(m_screenFade);

	//=======================================
	// リザルトUI
	//=======================================
	m_resultUI = std::make_shared<ResultUI>();
	m_resultUI->Init();

	AddObject(m_resultUI);
}

void GameScene::InitSetting()
{
	//=======================================
	// 設定UI
	//=======================================
	m_settingUI = std::make_shared<SettingUI>();
	m_settingUI->Init();
	AddObject(m_settingUI);

	//=======================================
	// TAB設定アイコン
	//=======================================
	//std::shared_ptr m_settingIconTex = std::make_shared<KdTexture>();
	//m_settingIconTex->Load("Asset/Textures/UI/Setting/SettingIcon.png");
}

void GameScene::InitAudio()
{
	//=======================================
	// 保存されている音量を取得
	//=======================================
	float bgmVolume = m_settingUI->GetBGMVolume();
	float seVolume = m_settingUI->GetSEVolume();

	//=======================================
	// BGM・SE音量を先に設定
	//=======================================
	KdAudioManager::Instance().SetBGMVolume(bgmVolume);
	KdAudioManager::Instance().SetSEVolume(seVolume);

	//=======================================
	// BGM開始
	//=======================================
	m_gameBGM = KdAudioManager::Instance().Play(
		"Asset/Sounds/BGM/BattleBGM2.wav",
		SoundType::BGM,
		true
	);
}

void GameScene::InitCamera()
{
	//=======================================
	// カメラ
	//=======================================
	m_tpsCamera = std::make_shared<TPSCamera>();
	m_tpsCamera->Init();
	m_tpsCamera->SetActive(true);

	//=======================================
	// カメラのめり込み判定対象
	//=======================================
	m_tpsCamera->RegistHitObject(m_stage);

	AddObject(m_tpsCamera);

	//=======================================
	// エフェクトマネージャーにカメラを設定
	//=======================================
	EffectManager::Instance().SetCamera(m_tpsCamera);

	//=======================================
	// Effekseerにカメラを設定
	//=======================================
	KdEffekseerManager::GetInstance().SetCamera(
		m_tpsCamera->WorkCamera()
	);
}

void GameScene::InitStage()
{
	//=======================================
	// ステージ
	//=======================================
	m_stage = std::make_shared<Stage>();
	m_stage->Init();

	AddObject(m_stage);
}

void GameScene::InitSky()
{
	//=======================================
	// 空
	//=======================================
	auto sky = std::make_shared<Sky>();
	sky->Init();
	sky->SetPos({ 0, 0, 0 });
	AddObject(sky);
}

void GameScene::InitPlayer()
{
	//=======================================
	// プレイヤー
	//=======================================
	m_player = std::make_shared<Player>();
	m_player->Init();
	m_player->SetTutorialMode(true);
	m_player->SetPos(Math::Vector3{ 0, 0, 0 });

	//=======================================
	// ゲーム開始演出
	//=======================================
	m_player->stateMachine->ChangeStateImmediate(
		std::make_unique<PlayerStateLanding>(),
		*m_player
	);
	AddObject(m_player);

	m_player->SetScoreManager(m_scoreManager);
}

void GameScene::InitUI()
{
	//=======================================
	// プレイヤーUI背景
	//=======================================
	m_playerUIBackground = std::make_shared<UIBackground>();
	m_playerUIBackground->Init();
	m_playerUIBackground->InitPlayerUI();
	m_playerUIBackground->SetVisible(true);

	AddObject(m_playerUIBackground);

	// スキルゲージ
	auto skillGauge = std::make_shared<SkillGauge>();
	skillGauge->Init();
	skillGauge->SetGauge(0, 500);

	// HPゲージ
	auto hpGauge = std::make_shared<HPGauge>();
	hpGauge->Init();
	hpGauge->SetGauge(100, 100);

	//=======================================
	// GAME CLEAR / GAME OVER ボタン
	//=======================================
	m_gameClearButton = std::make_shared<GameClearButton>();
	m_gameClearButton->Init();
	m_gameClearButton->SetVisible(false);

	AddObject(m_gameClearButton);

	//=======================================
	// カメラ設定
	//=======================================
	m_tpsCamera->SetTarget(m_player);

	//=======================================
	// プレイヤー設定
	//=======================================
	m_player->SetCamera(m_tpsCamera);

	m_player->RegisterUI(
		Player::UIType::SkillGauge,
		skillGauge
	);

	m_player->RegisterUI(
		Player::UIType::HPGauge,
		hpGauge
	);

	//=======================================
	// タイマー表示
	//=======================================
	m_timerText = std::make_shared<FontText>();

	m_timerText->InitMessage(
		"10:00",
		{ -550.0f, 300.0f },
		1.5f
	);

	// シアン系の文字色
	m_timerText->SetColor(
		{ 0.3f, 0.9f, 1.0f, 1.0f }
	);

	AddObject(m_timerText);
	//m_player->RegisterUI(
	//	Player::UIType::UltimateGauge,
	//	m_ultimateGauge
	//);
}

void GameScene::InitLights()
{
	//=======================================
	// 街灯・ボス戦エリアの発光位置
	// 座標は変更しない
	//=======================================
	const std::vector<LightData> lights =
	{
		// 街灯(位置、回転角度)
		{{ -5.75,  6.4,  -5.75 },{0,45,0}},
		{{ 20, 6.4,  -5.25 },{0,0,0} },
		{{ 45.75, 6.4, -5.75 },{0,-45,0} },
		{{ 20,  6.4,  5.25 },{0,0,0} },
		{{ 20,  6.4,  14.65 },{0,0,0} },
		{{ 20,  6.4,  25.35 },{0,0,0} },
		{{ 20,  6.4,  34.65 },{0,0,0} },
		{{ 20,  6.4,  45.5 },{0,0,0} },
		{{ 34.7,  6.4,  47.45 },{0,90,0} },
		{{ 45.5,  6.4,  47.45 },{0,90,0} },
		{{ 34,  6.4,  74 },{0,45,0} },
		{{ 45,  6.4,  20.9 },{0,90,0} },		
		{{ 45.85,  6.4,  85.95 },{0,45,0} },	
		
		{{ -5.45,  6.4,  20.9 },{0,90,0} },
		{{ -5.85,  6.4,  47.5 },{0,-45,0} },

		{{ 10,  6.4,  74.75},{0,0,0} },
		{{ -10, 6.4,  74.75 },{0,0,0} },
		{{ -30, 6.4,  74.75 },{0,0,0} },
		{{ -50, 6.4,  74.75 },{0,0,0} },
		{{ -70, 6.4,  74.75 },{0,0,0} },

		{{ 10,  6.4,  85.25 },{0,0,0} },
		{{ -10, 6.4,  85.25 },{0,0,0} },
		{{ -30, 6.4,  85.25 },{0,0,0} },
		{{ -50, 6.4,  85.25},{0,0,0} },
		{{ -70, 6.4,  85.25 },{0,0,0} },
		 
		{{ -74.5, 6.4, 112.5 },{0,90,0} },
		{{ -74.5, 6.4, 128.5 },{0,90,0} },
		{{ -74.25, 6.4, 145.75 },{0,45,0} },
		{{ -85.45, 6.4, 112.5 },{0,90,0} },
		{{ -85.45, 6.4, 128.5 },{0,90,0} },
		{{ -85.75, 6.4, 145.75 },{0,-45,0} },

		{{ -85.5, 6.4,  86.25 },{0,0,0} },

		{{ -74.5, 6.4,  55 },{0,90,0} },
		{{ -74.5, 6.4,  28.15 },{0,90,0} },
		{{ -74.5, 6.4,  1.5 },{0,90,0} },

		{{ -85.5, 6.4,  55 },{0,90,0} },
		{{ -85.5, 6.4,  28.15 },{0,90,0} },
		{{ -85.5, 6.4,   1.5 },{0,90,0} },
		{{ -85.75, 6.4, -15.75 },{0,45,0} },

		{{ -12.25, 6.4,  -4 },{0,45,0} },
		{{ -32.8, 6.4, -15.45 },{0,0,0} },
		{{ -52.85, 6.4, -15.5 },{0,0,0} },
		{{ -69.75, 6.4, -15.5 },{0,0,0} },
		{{ -69.5, 6.4,  -4.45 },{0,0,0} },

		// ボス戦エリアのライト
		{ { -34, 20, 10 },{0,0,0} }
	};

	//=======================================
	// Stage に座標を渡す
	// モデル位置とコーンライト位置は同じ
	//=======================================
	if (m_stage)
	{
		m_stage->SetLightPositions(lights);
	}
}

void GameScene::UpdateGameFlow()
{
	//=======================================
	// 制限時間更新
	// 設定画面が開いている間は更新しない
	//=======================================
	if (!IsSettingOpen() &&
		m_timeManager &&
		m_timeManager->IsRunning())
	{
		m_timeManager->Update(
			Application::Instance().GetDeltaTime()
		);

		// タイマー表示更新
		UpdateTimerText();

		// 時間切れ
		if (m_timeManager->IsTimeUp())
		{
			GameOver();
			return;
		}
	}

	switch (m_gamePhase)
	{
	case GamePhase::Tutorial:
		UpdateTutorial();
		break;

	case GamePhase::TutorialComplete:
		UpdateTutorialComplete();
		break;

	case GamePhase::Prepare:
		UpdatePrepare();
		break;

	case GamePhase::Battle:
		UpdateBattle();
		UpdateGameEnd();
		break;

	case GamePhase::Boss:
		UpdateBoss();
		UpdateGameEnd();
		break;

	case GamePhase::Clear:
	case GamePhase::GameOver:
		UpdateGameEnd();
		break;
	}
}

void GameScene::UpdateTutorial()
{
	if (m_gamePhase != GamePhase::Tutorial)
	{
		return;
	}

	switch (m_tutorialStep)
	{
		//---------------------------------------
		// 移動
		//---------------------------------------
	case TutorialStep::Move:
	{
		if (m_player && m_player->IsMoving())
		{
			m_tutorialStep = TutorialStep::LockOn;
		}

		break;
	}

	//---------------------------------------
	// ロックオン
	//---------------------------------------
	case TutorialStep::LockOn:
	{
		if (m_player && m_player->IsLockOn())
		{
			m_tutorialStep = TutorialStep::Attack;
		}

		break;
	}

	//---------------------------------------
	// 通常攻撃（3段コンボ）
	//---------------------------------------
	case TutorialStep::Attack:
	{
		if (m_player && m_player->IsComboFinished())
		{
			m_player->ResetComboFinished();
			m_tutorialStep = TutorialStep::Skill;
		}

		break;
	}

	//---------------------------------------
	// 強攻撃
	//---------------------------------------
	case TutorialStep::Skill:
	{
		if (m_player && m_player->IsSkillOnce())
		{
			// 回避チュートリアルへ移行
			m_tutorialStep = TutorialStep::Dodge;

			auto tutorialEnemy = GetTutorialEnemy();

			if (tutorialEnemy)
			{
				tutorialEnemy->StartTutorialAttack();
			}
		}

		break;
	}

	//---------------------------------------
	// 回避
	//---------------------------------------
	case TutorialStep::Dodge:
	{
		auto tutorialEnemy = GetTutorialEnemy();

		if (tutorialEnemy &&
			tutorialEnemy->IsTutorialAttackFinished())
		{
			if (m_player)
			{
				m_player->ResetJustDodgeSuccess();
			}

			//---------------------------------------
			// 必殺技チュートリアルへ移行
			//---------------------------------------
			m_tutorialStep = TutorialStep::Ultimate;

			//---------------------------------------
			// 必殺技チュートリアル開始時に敵のHPを変更
			//---------------------------------------
			tutorialEnemy->m_hpMax = 200.0f;
			tutorialEnemy->m_hp = 200.0f;

			// ULTゲージを最大にする
			if (m_player)
			{
				m_player->SetSkillGaugeMax();
			}
		}

		break;
	}

	//---------------------------------------
	// 必殺技
	//---------------------------------------
	case TutorialStep::Ultimate:
	{
		if (m_player && m_player->IsUltimateOnce())
		{
			// 必殺技発動フラグをリセット
			m_player->ResetUltimateActivated();

			//---------------------------------------
			// 敵撃破チュートリアルへ移行
			//---------------------------------------
			m_tutorialStep = TutorialStep::KillEnemy;
		}

		break;
	}

	//---------------------------------------
	// チュートリアル敵の撃破
	//---------------------------------------
	case TutorialStep::KillEnemy:
	{
		auto tutorialEnemy = GetTutorialEnemy();

		if (tutorialEnemy && !tutorialEnemy->IsAlive())
		{
			m_tutorialStep = TutorialStep::Finish;
		}

		break;
	}

	//---------------------------------------
	// チュートリアル終了
	//---------------------------------------
	case TutorialStep::Finish:
	{
		//---------------------------------------
		// チュートリアル終了時にMPをリセット
		//---------------------------------------
		if (m_player)
		{
			m_player->ResetSkillGauge();
		}

		//---------------------------------------
		// チュートリアル背景を非表示
		//---------------------------------------
		if (m_tutorialBackground)
		{
			m_tutorialBackground->SetVisible(false);
		}

		//---------------------------------------
		// 次のフェーズへ
		//---------------------------------------
		m_gamePhase = GamePhase::TutorialComplete;
		m_phaseTimer = 0.0f;

		break;
	}
	}

	// チュートリアル段階が変わったときだけ表示を更新
	if (m_gamePhase == GamePhase::Tutorial &&
		m_prevTutorialStep != m_tutorialStep)
	{
		UpdateTutorialText();
	}
}


void GameScene::UpdateTutorialComplete()
{
	if (m_gamePhase != GamePhase::TutorialComplete)
	{
		return;
	}

	m_phaseTimer += Application::Instance().GetDeltaTime();

	//=======================================
	// ゲームタイマー開始
	// チュートリアル終了演出後
	//=======================================
	if (m_timeManager && !m_timeManager->IsRunning())
	{
		m_timeManager->Start();
		UpdateTimerText();
	}

	// 2秒経過したら準備フェーズへ
	if (m_phaseTimer >= m_tutorialFinishTime)
	{
		// チュートリアル終了
		if (m_player)
		{
			m_player->SetTutorialMode(false);
			m_player->ResetLockOnTarget();
		}

		m_phaseTimer = 0.0f;
		NextPhase();
	}
}

void GameScene::UpdatePrepare()
{
	if (m_gamePhase != GamePhase::Prepare) { return; }
	if (!m_player) { return; }
	if (!m_battlePin) { return; }

	//---------------------------------------
	// 戦闘エリア内に入ったか
	//---------------------------------------
	if (!m_battlePin->IsInsideRange(m_player->GetPos())) { return; }

	//---------------------------------------
	// 戦闘開始
	//---------------------------------------
	m_battleStarted = false;

	//=======================================
	// 戦闘エリアに入ったのでピンを消す
	//=======================================
	m_battlePin->SetVisible(false);

	//---------------------------------------
	// ボス戦
	//---------------------------------------
	if (m_battleNo >= 6)
	{
		m_gamePhase = GamePhase::Boss;
		m_isBossSpawned = false;
		return;
	}

	//---------------------------------------
	// 通常戦闘
	//---------------------------------------

	m_gamePhase = GamePhase::Battle;
}

void GameScene::UpdateBattle()
{
	if (m_gamePhase != GamePhase::Battle) { return; }

	//---------------------------------------
	// Battle開始
	//---------------------------------------
	if (!m_battleStarted)
	{
		m_battleStarted = true;

		//---------------------------------------
		// 出現する敵だけ生成
		//---------------------------------------
		SpawnBattleEnemies();
		

		return;
	}

	//---------------------------------------
	// この戦闘で出現する敵の全滅確認
	//---------------------------------------
	if (!IsBattleEnemiesDead())
	{
		return;
	}

	//---------------------------------------
	// 戦闘終了
	//---------------------------------------
	m_battleStarted = false;

	//---------------------------------------
	// playerのHP回復
	//---------------------------------------
	if (m_player)
	{
		float healAmount =
			m_player->GetHpMax() * 0.25f;

		m_player->Heal(healAmount);
	}

	NextPhase();
}

void GameScene::UpdateBoss()
{
	if (m_gamePhase != GamePhase::Boss) { return; }
	if (m_isBossSpawned) { return; }

	m_isBossSpawned = true;

	//---------------------------------------
	// Boss生成
	//---------------------------------------
	m_boss = std::make_shared<Boss>();
	m_boss->Init();

	m_boss->SetPos({ -35, 0, 20 });

	m_boss->SetTarget(m_player);
	m_boss->SetCamera(m_tpsCamera);
	m_boss->SetGameScene(this);

	AddObject(m_boss);
}

void GameScene::UpdateGameEnd()
{
	//---------------------------------------
	// GAME CLEAR判定
	//---------------------------------------
	if (!m_isGameClear &&
		!m_isGameOver &&
		m_gamePhase == GamePhase::Boss &&
		m_boss &&
		m_boss->IsHPZero() &&
		m_clearSequence == ClearSequence::None)
	{
		m_boss->SetDeathPending(true);
		StartClearSequence();
	}

	//---------------------------------------
	// クリア演出更新
	//---------------------------------------
	if (m_clearSequence != ClearSequence::None &&
		m_clearSequence != ClearSequence::Finished)
	{
		UpdateClearSequence();
	}

	//---------------------------------------
	// リザルト演出更新
	//---------------------------------------
	if (m_gamePhase == GamePhase::Clear &&
		m_resultSequence != ResultSequence::None &&
		m_resultSequence != ResultSequence::Finished)
	{
		UpdateResultSequence();
	}

	//---------------------------------------
	// GAME OVER判定
	//---------------------------------------
	if (!m_isGameClear &&
		!m_isGameOver &&
		m_player &&
		!m_player->IsAlive() &&
		m_player->IsGameEnd())
	{
		GameOver();
	}

	//---------------------------------------
	// 終了後のボタン処理
	//---------------------------------------
	if (m_gamePhase == GamePhase::Clear ||
		m_gamePhase == GamePhase::GameOver)
	{
		if (m_gameClearButton &&
			m_gameClearButton->IsClicked())
		{
			if (m_gameBGM)
			{
				m_gameBGM->Stop();
				m_gameBGM = nullptr;
			}

			SceneManager::Instance().SetNextScene(
				SceneManager::SceneType::Title);
		}
	}
}

void GameScene::GameClear()
{
	m_isGameClear = true;
	m_gamePhase = GamePhase::Clear;

	//=======================================
	// スコア確定
	//=======================================
	if (m_scoreManager && m_timeManager)
	{
		m_scoreManager->Finalize(
			m_timeManager->GetElapsedTime()
		);
	}

	//=======================================
	// 設定画面が開いていたら閉じる
	//=======================================
	if (m_settingUI && m_settingUI->IsVisible())
	{
		m_settingUI->Close();
	}

	//=======================================
	// ゲームUIを非表示
	//=======================================
	SetGameUIVisible(false);

	if (m_player)
	{
		m_player->SetUltimatePointVisible(false);
		m_player->SetInputLock(true);
	}

	//=======================================
	// 設定アイコン非表示
	//=======================================
	if (m_settingIcon)
	{
		m_settingIcon->SetVisible(false);
	}

	//=======================================
	// タイトルに戻るボタンは演出終了まで隠す
	//=======================================
	if (m_gameClearButton)
	{
		m_gameClearButton->SetVisible(false);
	}

	//=======================================
	// ゲーム停止
	//=======================================
	StopGameObjects();

	//=======================================
	// 時間停止を解除
	//=======================================
	SceneManager::Instance().SetTimeScale(1.0f);

	//=======================================
	// リザルト演出開始
	//=======================================
	StartResultSequence();
}

void GameScene::GameOver()
{
	m_isGameOver = true;
	m_gamePhase = GamePhase::GameOver;

	//=======================================
	// タイマー停止
	//=======================================
	if (m_timeManager)
	{
		m_timeManager->Stop();
	}

	//=======================================
	// 設定画面が開いていたら閉じる
	//=======================================
	if (m_settingUI && m_settingUI->IsVisible())
	{
		m_settingUI->Close();
	}

	//=======================================
	// ゲームUIを通常状態に戻す
	//=======================================
	SetGameUIVisible(true);

	if (m_player)
	{
		m_player->SetUltimatePointVisible(true);
		m_player->SetInputLock(true);
	}

	//=======================================
	// ゲーム停止
	//=======================================
	StopGameObjects();

	//=======================================
	// 時間停止を解除
	//=======================================
	SceneManager::Instance().SetTimeScale(1.0f);

	//=======================================
	// マウスカーソル表示
	//=======================================
	while (ShowCursor(TRUE) < 0)
	{
	}

	ClipCursor(nullptr);
	//=======================================
	// GAME OVER表示
	//=======================================
	auto overText = std::make_shared<FontText>();
	overText->InitMessage("ＧＡＭＥ ＯＶＥＲ", { 1.5f,0.0f }, 3.0f);
	AddObject(overText);

	//=======================================
	// タイトルに戻るボタン表示
	//=======================================
	if (m_gameClearButton)
	{
		m_gameClearButton->SetVisible(true);
	}
}

void GameScene::StopGameObjects()
{
	//---------------------------------------
	// プレイヤー停止
	//---------------------------------------
	if (m_player)
	{
		m_player->SetGameEnd(true);
	}

	//---------------------------------------
	// 敵・ボス停止
	//---------------------------------------
	for (auto& obj : SceneManager::Instance().GetObjList())
	{
		if (auto enemy = std::dynamic_pointer_cast<EnemyBase>(obj))
		{
			enemy->SetGameEnd(true);
		}

		if (auto boss = std::dynamic_pointer_cast<BossBase>(obj))
		{
			boss->SetGameEnd(true);
		}
	}

	//---------------------------------------
	// カメラ操作停止
	//---------------------------------------
	if (m_tpsCamera)
	{
		m_tpsCamera->m_mouseFree = true;
	}

	//---------------------------------------
	// マウス解放
	//---------------------------------------
	ClipCursor(nullptr);
}

void GameScene::UpdateSetting()
{
	if (m_gamePhase == GamePhase::GameOver ||
		m_gamePhase == GamePhase::Clear)
	{
		return;
	}

	bool settingKey =
		(GetAsyncKeyState(VK_TAB) & 0x8000) != 0;

	//---------------------------------------
	// TABキーを押した瞬間だけ処理
	//---------------------------------------
	if (settingKey && !m_settingKeyPrev)
	{
		if (!m_settingUI)
		{
			return;
		}

		if (m_settingUI->IsVisible())
		{
			CloseSetting();
		}
		else
		{
			OpenSetting();
		}
	}

	m_settingKeyPrev = settingKey;
}

void GameScene::OpenSetting()
{
	if (!m_settingUI)
	{
		return;
	}

	//---------------------------------------
	// 設定画面を開く
	//---------------------------------------
	m_settingUI->Open();

	if (m_settingIcon)
	{
		m_settingIcon->SetVisible(false);
	}

	//---------------------------------------
	// ゲームUI非表示
	//---------------------------------------
	SetGameUIVisible(false);

	//---------------------------------------
	// 必殺技ポイント非表示
	//---------------------------------------
	if (m_player)
	{
		m_player->SetUltimatePointVisible(false);
	}

	//---------------------------------------
	// 戦闘エリアピン非表示
	//---------------------------------------
	if (m_battlePin && m_gamePhase == GamePhase::Prepare)
	{
		m_battlePin->SetVisible(false);
	}

	//---------------------------------------
	// フライテキスト非表示
	//---------------------------------------
	SetFlyTextVisible(false);

	//---------------------------------------
	// プレイヤー入力をロック
	//---------------------------------------
	if (m_player)
	{
		m_player->SetInputLock(true);
	}

	//---------------------------------------
	// ゲーム停止
	//---------------------------------------
	SceneManager::Instance().SetTimeScale(0.0f);

	//---------------------------------------
	// マウスを自由にする
	//---------------------------------------
	if (m_tpsCamera)
	{
		m_tpsCamera->m_mouseFree = true;
	}

	//----------------------.------------------
	// マウスカーソル表示
	//---------------------------------------
	while (ShowCursor(TRUE) < 0)
	{
	}

	ClipCursor(nullptr);
}

void GameScene::CloseSetting()
{
	if (!m_settingUI)
	{
		return;
	}

	//---------------------------------------
	// 設定画面を閉じる
	//---------------------------------------
	m_settingUI->Close();

	if (m_settingIcon)
	{
		m_settingIcon->SetVisible(true);
	}

	//---------------------------------------
	// ゲームUI表示
	//---------------------------------------
	SetGameUIVisible(true);

	//---------------------------------------
	// 必殺技ポイント再表示
	//---------------------------------------
	if (m_player)
	{
		m_player->SetUltimatePointVisible(true);
	}

	//---------------------------------------
	// 戦闘エリアピン再表示
	//---------------------------------------
	if (m_battlePin && m_gamePhase == GamePhase::Prepare)
	{
		m_battlePin->SetVisible(true);
	}

	//---------------------------------------
	// フライテキスト表示
	//---------------------------------------
	SetFlyTextVisible(true);

	//---------------------------------------
	// プレイヤー入力解除
	//---------------------------------------
	if (m_player)
	{
		m_player->SetInputLock(false);
	}

	//---------------------------------------
	// ゲーム再開
	//---------------------------------------
	SceneManager::Instance().SetTimeScale(1.0f);

	//---------------------------------------
	// マウスをゲーム操作に戻す
	//---------------------------------------
	if (m_tpsCamera)
	{
		m_tpsCamera->m_mouseFree = false;
	}

	//---------------------------------------
	// マウスカーソル非表示
	//---------------------------------------
	while (ShowCursor(FALSE) >= 0)
	{
	}

	ClipCursor(nullptr);
}

void GameScene::UpdateAudioVolume()
{
	if (!m_settingUI)
	{
		return;
	}

	//---------------------------------------
	// BGM音量
	//---------------------------------------
	float bgmVolume = m_settingUI->GetBGMVolume();

	if (m_gameBGM)
	{
		m_gameBGM->SetVolume(bgmVolume);
	}

	//---------------------------------------
	// SE音量
	//---------------------------------------
	float seVolume = m_settingUI->GetSEVolume();

	KdAudioManager::Instance().SetSEVolume(seVolume);
}

//==================================================
// タイマー表示更新
//==================================================
void GameScene::UpdateTimerText()
{
	if (!m_timeManager || !m_timerText)
	{
		return;
	}

	// 残り時間を取得
	float remainingTime =
		m_timeManager->GetRemainingTime();

	// 切り上げて秒数に変換
	int totalSeconds =
		static_cast<int>(std::ceil(remainingTime));

	// 表示秒数が変わっていなければ更新しない
	if (totalSeconds == m_prevTimerDisplaySeconds)
	{
		return;
	}

	m_prevTimerDisplaySeconds = totalSeconds;

	// 分・秒に変換
	int minutes = totalSeconds / 60;
	int seconds = totalSeconds % 60;

	// 文字列を作成
	std::string timeText =
		(minutes < 10 ? "0" : "") +
		std::to_string(minutes) +
		":" +
		(seconds < 10 ? "0" : "") +
		std::to_string(seconds);

	m_timerText->SetMessageText(timeText);
}

void GameScene::NextPhase()
{
	//---------------------------------------
	// 次の戦闘番号へ
	//---------------------------------------
	m_battleNo++;

	//---------------------------------------
	// 次の戦闘地点を取得
	//---------------------------------------
	m_battleStartPos = GetBattleStartPos(m_battleNo);

	//---------------------------------------
	// ピンを次の戦闘地点へ移動
	//---------------------------------------
	if (m_battlePin)
	{
		m_battlePin->SetPos(m_battleStartPos);
		m_battlePin->SetVisible(true);
	}

	//---------------------------------------
	// 戦闘準備へ移行
	//---------------------------------------
	m_gamePhase = GamePhase::Prepare;
}

void GameScene::UpdateDebug()
{
	static bool prevF[6] = {};

	const int keys[6] =
	{
		VK_F1,
		VK_F2,
		VK_F3,
		VK_F4,
		VK_F5,
		VK_F6
	};

	for (int i = 0; i < 6; ++i)
	{
		bool now = (GetAsyncKeyState(keys[i]) & 0x8000) != 0;

		// キーを押した瞬間だけ実行
		if (now && !prevF[i])
		{
			DebugSkipToBattle(i+1);
		}

		prevF[i] = now;
	}
}

void GameScene::SpawnBattleEnemies()
{
	//=======================================
	// 今回のフェイズで出現する敵の設定
	//=======================================
	std::vector<EnemySpawnInfo> spawnList;

	switch (m_battleNo)
	{
	case 0:
		spawnList =
		{
			{
				EnemyType::TutorialEnemy,
				1,
				{ 0, 0, 5 },
				{ 0, 0, 0 },
				0.0f
			}
		};
		break;

		//=======================================
		// Battle 1
		//=======================================
	case 1:
		spawnList =
		{
			{
				EnemyType::Enemy1,
				3,					//出現数
				{ -3, 0, 30 },		//基準位置
				{ 3, 0, 0 },		//横一列の間隔
				0.0f				//隊列の回転角度	
			},

			{
				EnemyType::Enemy2,
				2,
				{ -1.5, 0, 35 },
				{ 3, 0, 0 },
				0.0f
			}
		};
		break;

		//=======================================
		// Battle 2
		//=======================================
	case 2:
		spawnList =
		{
			{
				EnemyType::Enemy1,
				2,
				{ -10, 0, 82 },
				{ 4, 0, 0 },
				90.0f
			},

			{
				EnemyType::Enemy3,
				3,
				{ -8, 0, 83 },
				{ 3, 0, 0 } ,
				90.0f
			}
		};
		break;

		//=======================================
		// Battle 3
		//=======================================
	case 3:
		spawnList =
		{
			{
				EnemyType::Enemy1,
				1,
				{ -75, 0, 80 },
				{ 0, 0, 0 } ,
				90.0f
			},

			{
				EnemyType::Enemy2,
				2,
				{ -79, 0, 81.5 },
				{ 3, 0, 0 } ,
				90.0f
			},

			{
				EnemyType::Enemy4,
				3,
				{ -83, 0, 83 },
				{ 3, 0, 0 } ,
				90.0f
			}
		};
		break;

		//=======================================
		// Battle 4
		//=======================================
	case 4:
		spawnList =
		{
			{
				EnemyType::Enemy3,
				3,
				{ -84, 0, 130 },
				{ 4, 0, 0 },
				0.0f
			},

			{
				EnemyType::Enemy5,
				1,
				{ -80, 0, 127 },
				{ 0, 0, 0 },
				0.0f
			}
		};
		break;

		//=======================================
		// Battle 5
		//=======================================
	case 5:
		spawnList =
		{
			{
				EnemyType::Enemy1,
				5,
				{ -76, 0, 20 },
				{ 2, 0, 0 } ,
				180.0f
			},

			{
				EnemyType::Enemy4,
				2,
				{ -78, 0, 25 },
				{ 4, 0, 0 } ,
				180.0f
			}
		};
		break;

	default:
		break;
	}

	//=======================================
	// 敵を生成
	//=======================================
	m_battleEnemies.clear();

	//=======================================
	// 敵生成処理
	//=======================================
	auto createEnemy = [this](EnemyType type) -> std::shared_ptr<EnemyBase>
	{
		std::shared_ptr<EnemyBase> enemy;

		switch (type)
		{
		case EnemyType::TutorialEnemy:
			enemy = std::make_shared<TutorialEnemy>();
			break;

		case EnemyType::Enemy1:
			enemy = std::make_shared<Enemy1>();
			break;

		case EnemyType::Enemy2:
			enemy = std::make_shared<Enemy2>();
			break;

		case EnemyType::Enemy3:
			enemy = std::make_shared<Enemy3>();
			break;

		case EnemyType::Enemy4:
			enemy = std::make_shared<Enemy4>();
			break;

		case EnemyType::Enemy5:
			enemy = std::make_shared<Enemy5>();
			break;

		default:
			return nullptr;
		}

		enemy->Init(m_battleNo);

		return enemy;
	};

	for (const auto& info : spawnList)
	{
		//=======================================
		// 隊列の回転行列を作成
		//=======================================
		float angleRad =
			DirectX::XMConvertToRadians(info.angleY);

		Math::Matrix rotMat =
			Math::Matrix::CreateRotationY(angleRad);

		for (int i = 0; i < info.count; ++i)
		{
			//=======================================
			// 敵を生成
			//=======================================
			std::shared_ptr<EnemyBase> enemy =
				createEnemy(info.type);

			if (!enemy)
			{
				continue;
			}

			//=======================================
			// 隊列全体を回転させて配置
			//=======================================
			Math::Vector3 localOffset =
				info.offset * static_cast<float>(i);

			Math::Vector3 rotatedOffset =
				Math::Vector3::TransformNormal(
					localOffset,
					rotMat
				);

			Math::Vector3 pos =
				info.startPos + rotatedOffset;

			enemy->SetPos(pos);

			//=======================================
			// プレイヤー・カメラ・シーン設定
			//=======================================
			enemy->SetTarget(m_player);
			enemy->SetCamera(m_tpsCamera);
			enemy->SetGameScene(this);
			enemy->LookAtPlayer();

			//=======================================
			// シーンに登録
			//=======================================
			AddObject(enemy);

			//=======================================
			// 全滅判定用リストに登録
			//=======================================
			m_battleEnemies.push_back(enemy);
		}
	}
}

bool GameScene::IsBattleEnemiesDead()
{
	//=======================================
	// 今回のフェイズで出現した敵を確認
	//=======================================
	for (const auto& enemy : m_battleEnemies)
	{
		// 生存している敵が1体でもいれば戦闘継続
		if (enemy && enemy->IsAlive())
		{
			return false;
		}
	}

	// 全員倒されていれば戦闘終了
	return true;
}

std::shared_ptr<TutorialEnemy> GameScene::GetTutorialEnemy()
{
	if (m_battleNo != 0)
	{
		return nullptr;
	}

	for (const auto& enemy : m_battleEnemies)
	{
		auto tutorialEnemy =
			std::dynamic_pointer_cast<TutorialEnemy>(enemy);

		if (tutorialEnemy)
		{
			return tutorialEnemy;
		}
	}

	return nullptr;
}

//==============================================================
// クリア演出開始
//==============================================================
void GameScene::StartClearSequence()
{
	//=======================================
	// ボス撃破時にタイマー停止
	//=======================================
	if (m_timeManager)
	{
		m_timeManager->Stop();
	}

	if (m_clearSequence != ClearSequence::None)
	{
		return;
	}

	m_clearSequence = ClearSequence::CameraToBoss;
	m_clearSequenceTimer = 0.0f;
	m_isPlayerRetreated = false;
	m_clearRetreatStartPos = Math::Vector3::Zero;
	m_clearRetreatDirection = Math::Vector3::Zero;

	if (m_player)
	{
		m_player->SetInputLock(true);
	}

	if (m_tpsCamera)
	{
		m_tpsCamera->m_mouseFree = true;
	}

	// ボスの死亡開始時にカメラをボスへ近づける
	if (m_boss && m_tpsCamera)
	{
		Math::Vector3 bossPos = m_boss->GetPos();

		Math::Vector3 cameraPos =
			bossPos + Math::Vector3(0.0f, 2.0f, -4.0f);

		Math::Vector3 lookAtPos =
			bossPos + Math::Vector3(0.0f, 1.5f, 0.0f);

		m_tpsCamera->StartClearCameraMove(
			cameraPos,
			lookAtPos,
			1.5f
		);
	}
}

//==============================================================
// クリア演出更新
//==============================================================
void GameScene::UpdateClearSequence()
{
	const float deltaTime =
		Application::Instance().GetDeltaTime();

	m_clearSequenceTimer += deltaTime;

	switch (m_clearSequence)
	{
		//---------------------------------------
		// ボス側へのカメラ移動完了待ち
		//---------------------------------------
	case ClearSequence::CameraToBoss:
	{
		const bool cameraFinished =
			!m_tpsCamera ||
			m_tpsCamera->IsClearCameraMoveFinished();

		if (cameraFinished)
		{
			// ボスの死亡演出を開始
			if (m_boss)
			{
				m_boss->SetDeathEffectPaused(true);
				m_boss->StartDeath();
			}

			m_clearSequence = ClearSequence::BossDeath;
			m_clearSequenceTimer = 0.0f;
		}
		break;
	}

	//---------------------------------------
	// ボスの死亡アニメーション・消滅待ち
	//---------------------------------------
	case ClearSequence::BossDeath:
	{
		// ボスが存在しない場合は、後退処理を飛ばす
		if (!m_boss)
		{
			m_isPlayerRetreated = true;
		}

		// プレイヤーの後退が終わるまでは、
		// ボスの爆発・ディゾルブ完了を待たない
		if (!m_isPlayerRetreated)
		{
			// ボスの死亡アニメーションが終わったら後退準備へ
			if (m_boss && m_boss->IsDeathAnimationFinished())
			{
				m_clearSequence = ClearSequence::RetreatWait;
				m_clearSequenceTimer = 0.0f;
			}

			break;
		}

		// プレイヤーの後退後、ボスの死亡演出完了を待つ
		if (m_boss && !m_boss->IsDeathSequenceFinished())
		{
			break;
		}

		// プレイヤー側へのカメラ移動を開始
		if (m_tpsCamera && m_player)
		{
			const Math::Vector3 playerPos =
				m_player->GetPos();

			// ボスがいた方向を基準にカメラを配置する
			Math::Vector3 cameraDirection =
				Math::Vector3(0.0f, 0.0f, 1.0f);

			if (m_boss)
			{
				cameraDirection =
					playerPos - m_boss->GetPos();

				cameraDirection.y = 0.0f;

				if (cameraDirection.LengthSquared() > 0.0001f)
				{
					cameraDirection.Normalize();
				}
				else
				{
					cameraDirection =
						Math::Vector3(0.0f, 0.0f, 1.0f);
				}
			}

			// プレイヤーの正面側から見下ろす位置
			const Math::Vector3 cameraPos =
				playerPos
				- cameraDirection * 4.0f
				+ Math::Vector3(0.0f, 2.0f, 0.0f);

			// プレイヤーの上半身付近を見る
			const Math::Vector3 lookAtPos =
				playerPos
				+ Math::Vector3(0.0f, 1.5f, 0.0f);

			// 1.5秒かけてカメラを移動
			m_tpsCamera->StartClearCameraMove(
				cameraPos,
				lookAtPos,
				1.5f
			);
		}

		// プレイヤー側カメラの移動待ちへ
		m_clearSequence = ClearSequence::CameraToPlayer;
		m_clearSequenceTimer = 0.0f;

		break;
	}
	//---------------------------------------
	// プレイヤー正面へのカメラ移動完了待ち
	//---------------------------------------
	case ClearSequence::CameraToPlayer:
	{
		const bool cameraFinished =
			!m_tpsCamera ||
			m_tpsCamera->IsClearCameraMoveFinished();

		if (cameraFinished)
		{
			if (!m_player)
			{
				FinishClearSequence();
				break;
			}

			// ジャンプ演出開始
			m_clearSequence = ClearSequence::PlayerJump;
			m_clearSequenceTimer = 0.0f;

			// プレイヤーの操作をロック
			m_player->SetInputLock(true);

			// ジャンプアニメーションを再生
			m_player->PlayAnimationAuto("Jump", false);
		}

		break;
	}


	//---------------------------------------
	// プレイヤーのジャンプ演出
	//---------------------------------------
	case ClearSequence::PlayerJump:
	{
		if (!m_player)
		{
			FinishClearSequence();
			break;
		}

		// ジャンプアニメーションの終了を待つ
		if (m_player->m_animator.IsAnimationEnd())
		{
			// プレイヤー本体を非表示にする
			m_player->SetHidden(true);

			// クリア演出終了
			FinishClearSequence();
		}

		break;
	}

	//---------------------------------------
	// プレイヤー退避開始まで待機
	//---------------------------------------
	case ClearSequence::RetreatWait:
	{
		if (!m_player)
		{
			// プレイヤーがいない場合は退避をスキップ
			m_isPlayerRetreated = true;

			if (m_boss)
			{
				m_boss->SetDeathEffectPaused(false);
			}

			m_clearSequence = ClearSequence::BossDeath;
			m_clearSequenceTimer = 0.0f;
			break;
		}

		if (m_clearSequenceTimer >= m_clearRetreatWaitTime)
		{
			// 退避開始位置を保存
			m_clearRetreatStartPos = m_player->GetPos();

			// ボスの方向を取得（水平方向のみ）
			Math::Vector3 toBoss = m_boss->GetPos() - m_player->GetPos();
			toBoss.y = 0.0f;

			if (toBoss.Length() > 0.001f)
			{
				toBoss.Normalize();

				// ボスの方向を向かせる
				float angleY = atan2f(toBoss.x, toBoss.z);
				angleY += DirectX::XM_PI;
				m_player->SetAngleY(DirectX::XMConvertToDegrees(angleY));

				// ボスから離れる方向へ後退
				m_clearRetreatDirection = -toBoss;
			}
			else
			{
				// ボスと同じ位置にいる場合は現在の後方へ
				m_clearRetreatDirection = -m_player->GetForward();
			}			m_clearRetreatDirection.y = 0.0f;
			
			if (m_clearRetreatDirection.LengthSquared() > 0.0001f)
			{
				m_clearRetreatDirection.Normalize();
			}
			else
			{
				m_clearRetreatDirection = { 0.0f, 0.0f, -1.0f };
			}

			// 回避アニメーション開始
			m_player->PlayAnimationAuto("Dodge", false);

			m_clearSequence = ClearSequence::PlayerRetreat;
			m_clearSequenceTimer = 0.0f;
		}

		break;
	}

	//---------------------------------------
	// 回避アニメーションで大きく後退
	//---------------------------------------
	case ClearSequence::PlayerRetreat:
	{
		if (!m_player)
		{
			m_isPlayerRetreated = true;

			if (m_boss)
			{
				m_boss->SetDeathEffectPaused(false);
			}

			m_clearSequence = ClearSequence::BossDeath;
			m_clearSequenceTimer = 0.0f;
			break;
		}

		// 0.0 ～ 1.0 の移動進行度
		float t = m_clearSequenceTimer / m_clearRetreatDuration;
		t = std::clamp(t, 0.0f, 1.0f);

		// 最初と最後を滑らかにする
		float easeT = t * t * (3.0f - 2.0f * t);

		// 後方へ移動
		Math::Vector3 retreatPos =
			m_clearRetreatStartPos
			+ m_clearRetreatDirection
			* (m_clearRetreatDistance * easeT);

		// ボスの方向を向き続ける
		Math::Vector3 toBoss = m_boss->GetPos() - m_player->GetPos();
		toBoss.y = 0.0f;

		if (toBoss.Length() > 0.001f)
		{
			toBoss.Normalize();

			float angleY = atan2f(toBoss.x, toBoss.z);

			// プレイヤーの正面方向に合わせて180度補正
			angleY += DirectX::XM_PI;

			m_player->SetAngleY(DirectX::XMConvertToDegrees(angleY));
		}

		m_player->MoveWithWallSlide(
			retreatPos - m_player->GetPos()
		);
		if (t >= 1.0f)
		{
			//// 最終位置を確定
			//m_player->SetPos(
			//	m_clearRetreatStartPos
			//	+ m_clearRetreatDirection * m_clearRetreatDistance
			//);

			// 退避完了
			m_isPlayerRetreated = true;

			// ボスの爆発・消滅演出を再開
			if (m_boss)
			{
				m_boss->SetDeathEffectPaused(false);
			}

			// ボスの消滅完了待ちに戻る
			m_clearSequence = ClearSequence::BossDeath;
			m_clearSequenceTimer = 0.0f;
		}

		break;
	}

	default:
		break;
	}
}

//==============================================================
// クリア演出終了
//==============================================================
void GameScene::FinishClearSequence()
{
	if (m_clearSequence == ClearSequence::Finished)
	{
		return;
	}

	m_clearSequence = ClearSequence::Finished;

	// 演出が終わってから結果画面を表示
	GameClear();
}

void GameScene::InitBattleStartPin()
{
	m_battlePin =
		std::make_shared<BattlePin>();

	m_battlePin->Init();

	m_battlePin->SetPos(m_battleStartPos);
	m_battlePin->SetCamera(m_tpsCamera);

	//---------------------------------------
	// プレイヤー位置
	//---------------------------------------
	m_battlePin->SetPlayerPos(
		m_player->GetPos()
	);

	//---------------------------------------
	// 戦闘開始範囲
	//---------------------------------------
	m_battlePin->SetBattleRange(5.0f);

	//---------------------------------------
	// チュートリアル中は非表示
	//---------------------------------------
	m_battlePin->SetVisible(false);

	AddObject(m_battlePin);
}

void GameScene::StartResultSequence()
{
	if (m_resultSequence != ResultSequence::None)
	{
		return;
	}

	m_resultSequence = ResultSequence::FadeToBlack;

	// リザルトUI開始フラグをリセット
	m_resultUIStarted = false;

	// 画面を暗転させる
	if (m_screenFade)
	{
		m_screenFade->StartFadeIn(0.8f);
	}
}

//==============================================================
// リザルト演出更新
//==============================================================
void GameScene::UpdateResultSequence()
{
	switch (m_resultSequence)
	{
		//---------------------------------------
		// 暗転
		//---------------------------------------
	case ResultSequence::FadeToBlack:
	{
		if (!m_screenFade)
		{
			m_resultSequence = ResultSequence::ResultDisplay;
			break;
		}

		if (m_screenFade->IsFinished() &&
			m_screenFade->IsBlack())
		{
			// 暗転状態を維持する
			m_resultCameraWaitTimer = 0.0f;

			// リザルト用カメラ移動
			if (m_tpsCamera)
			{
				Math::Vector3 lookAtPos = { -75.0f, 3.0f, 80.0f };
				Math::Vector3 cameraPos = { -60.0f, 2.0f, 80.0f };

				//m_tpsCamera->SetResultFov(0.0f);
				m_tpsCamera->StartClearCameraMove(cameraPos, lookAtPos, 2.0f);
			}

			m_resultSequence = ResultSequence::CameraMove;
		}

		break;
	}

	//---------------------------------------
	// カメラ移動
	//---------------------------------------
	case ResultSequence::CameraMove:
	{
		// カメラ移動完了後も暗転を維持する
		if (m_tpsCamera &&
			m_tpsCamera->IsClearCameraMoveFinished())
		{
			m_resultCameraWaitTimer +=
				Application::Instance().GetDeltaTime();

			// 1秒間、暗転状態を維持
			if (m_resultCameraWaitTimer >= 0.5f)
			{
				m_resultSequence = ResultSequence::FadeFromBlack;

				if (m_screenFade)
				{
					m_screenFade->StartFadeOut(0.8f);
				}
				else
				{
					m_resultSequence = ResultSequence::ResultDisplay;
				}
			}
		}

		break;
	}
	//---------------------------------------
	// 暗転解除
	//---------------------------------------
	case ResultSequence::FadeFromBlack:
	{
		if (!m_screenFade ||
			(m_screenFade->IsFinished() &&
				!m_screenFade->IsBlack()))
		{
			m_resultSequence = ResultSequence::ResultDisplay;
		}

		break;
	}

	//---------------------------------------
	// リザルト表示
	//---------------------------------------
	case ResultSequence::ResultDisplay:
	{
		//=======================================
		// リザルトUI開始
		//=======================================
		if (!m_resultUIStarted)
		{
			if (m_resultUI && m_scoreManager)
			{
				//m_resultUI->SetScoreData(
				//	m_scoreManager->GetBaseScore(),
				//	m_scoreManager->GetTimePenalty(),
				//	m_scoreManager->GetDamagePenalty(),
				//	m_scoreManager->GetFinalScore(),
				//	m_scoreManager->GetRankText()
				//);

				m_resultUI->SetScoreData(
					m_scoreManager->GetTimeScore(),
					m_scoreManager->GetDamageScore(),
					m_scoreManager->GetFinalScore(),
					m_scoreManager->GetRankText()
				);

				m_resultUI->Start();
			}

			m_resultUIStarted = true;
		}

		//=======================================
		// リザルト演出終了
		//=======================================
		if (m_resultUI && m_resultUI->IsFinished())
		{
			// タイトルに戻るボタンを表示
			if (m_gameClearButton)
			{
				m_gameClearButton->SetVisible(true);
			}

			// マウスカーソル表示
			while (ShowCursor(TRUE) < 0)
			{
			}

			ClipCursor(nullptr);

			m_resultSequence = ResultSequence::Finished;
		}

		break;
	}

	default:
		break;
	}
}

void GameScene::DebugSkipToBattle(int targetBattleNo)
{
	// 1～6以外は対象外
	if (targetBattleNo < 1 || targetBattleNo > 6)
	{
		return;
	}

	//========================================
	// 1. チュートリアル関連をすべて完了・消去状態にする
	//========================================
	if (m_tutorialText)
	{
		m_tutorialText->SetExpired();
		m_tutorialText = nullptr;
	}

	if (m_tutorialBackground)
	{
		m_tutorialBackground->SetExpired();
		m_tutorialBackground = nullptr;
	}

	m_tutorialStep = TutorialStep::Finish;
	m_prevTutorialStep = TutorialStep::Finish;
	m_phaseTimer = 0.0f;

	//========================================
	// 2. それ以前のフェイズで残っている敵を消す
	//========================================
	for (auto& enemy : m_battleEnemies)
	{
		if (enemy)
		{
			enemy->SetExpired();
		}
	}
	m_battleEnemies.clear();

	//========================================
	// 3. プレイヤーを通常戦闘モード（非チュートリアル）にする
	//========================================
	if (m_player)
	{
		m_player->SetTutorialMode(false);
		m_player->ResetLockOnTarget();
		m_player->ResetSkillGauge();
	}

	//========================================
	// 4. 指定されたフェイズ番号をセット
	//========================================
	m_battleNo = targetBattleNo;
	m_battleStarted = false;

	//========================================
	// 5. 指定フェイズの BattlePin を配置・表示
	//    (m_battleNo == 6 のときはボス戦前のピンになる)
	//========================================
	m_battleStartPos = GetBattleStartPos(m_battleNo);

	if (m_battlePin)
	{
		m_battlePin->SetPos(m_battleStartPos);
		m_battlePin->SetVisible(true);
	}

	//========================================
	// 6. プレイヤーをピンの10m手前へ移動
	//========================================
	if (m_player && m_battlePin)
	{
		Math::Vector3 direction = GetBattleStartDirection(m_battleNo);
		direction.y = 0.0f;

		if (direction.LengthSquared() > 0.00001f)
		{
			direction.Normalize();
			Math::Vector3 playerPos = m_battlePin->GetPos() - direction * 10.0f;
			m_player->SetPos(playerPos);
		}
	}

	//========================================
	// 7. 指定フェイズの「戦闘準備（ピンに入る前）」にする
	//========================================
	m_gamePhase = GamePhase::Prepare;

	//========================================
	// 8. タイマーが動いていなければ開始
	//========================================
	if (m_timeManager && !m_timeManager->IsRunning())
	{
		m_timeManager->Start();
		UpdateTimerText();
	}
}
void GameScene::SetGameUIVisible(bool visible)
{
	//---------------------------------------
	// プレイヤーUI背景
	//---------------------------------------
	if (m_playerUIBackground)
	{
		m_playerUIBackground->SetVisible(visible);
	}

	//---------------------------------------
	// プレイヤーUI
	//---------------------------------------
	if (m_player)
	{
		auto hp =
			m_player->GetUI<HPGauge>(
				Player::UIType::HPGauge);

		if (hp)
		{
			hp->SetVisible(visible);
		}

		auto skill =
			m_player->GetUI<SkillGauge>(
				Player::UIType::SkillGauge);

		if (skill)
		{
			skill->SetVisible(visible);
		}
	}

	//---------------------------------------
	// タイマー表示
	//---------------------------------------
	if (m_timerText)
	{
		m_timerText->SetVisible(visible);
	}

	//---------------------------------------
	// 敵・ボスのHPゲージ
	//---------------------------------------
	for (auto& obj : SceneManager::Instance().GetObjList())
	{
		if (auto enemy =
			std::dynamic_pointer_cast<EnemyBase>(obj))
		{
			enemy->SetHPGaugeVisible(visible);
		}

		if (auto boss =
			std::dynamic_pointer_cast<BossBase>(obj))
		{
			boss->SetHPGaugeVisible(visible);
		}
	}

	//---------------------------------------
	// チュートリアル文字
	//---------------------------------------
	if (m_tutorialText)
	{
		m_tutorialText->SetVisible(
			visible &&
			m_gamePhase == GamePhase::Tutorial
		);
	}

	//---------------------------------------
	// チュートリアル背景
	//---------------------------------------
	if (m_tutorialBackground)
	{
		m_tutorialBackground->SetVisible(
			visible &&
			m_gamePhase == GamePhase::Tutorial &&
			m_tutorialStep != TutorialStep::Finish
		);
	}
}

void GameScene::SetFlyTextVisible(bool visible)
{
	for (auto& obj : SceneManager::Instance().GetObjList())
	{
		auto fly = std::dynamic_pointer_cast<FontText>(obj);

		if (fly)
		{
			fly->SetVisible(visible);
		}
	}
}

bool GameScene::IsSettingOpen() const
{
	return m_settingUI && m_settingUI->IsVisible();
}

void GameScene::UpdateTutorialText()
{
	// チュートリアル段階が変わっていなければ何もしない
	if (m_prevTutorialStep == m_tutorialStep) { return; }

	//---------------------------------------
	// 前の文字を消す
	//---------------------------------------
	if (m_tutorialText)
	{
		m_tutorialText->SetExpired();
		m_tutorialText = nullptr;
	}

	//---------------------------------------
	// チュートリアル背景を初回だけ生成
	//---------------------------------------
	if (!m_tutorialBackground)
	{
		m_tutorialBackground = std::make_shared<UIBackground>();

		m_tutorialBackground->Init();
		m_tutorialBackground->InitTutorial(
			{ 0.0f, -270.0f },
			650.0f,
			150.0f
		);

		m_tutorialBackground->SetVisible(true);

		// 文字より先に登録して背景を描画する
		AddObject(m_tutorialBackground);
	}
	else
	{
		m_tutorialBackground->SetVisible(true);
	}

	//---------------------------------------
	// 新しい文字を作る
	//---------------------------------------
	m_tutorialText = std::make_shared<FontText>();

	switch (m_tutorialStep)
	{
	case TutorialStep::Move:
		m_tutorialText->InitMessage(
			"目標チュートリアルをクリア\nキャラクターの移動\nＷＡＳＤで前後左右に移動",
			{ 0.0f, -230.0f },
			1.0f
		);
		break;

	case TutorialStep::LockOn:
		m_tutorialText->InitMessage(
			"目標チュートリアルをクリア\nＱを押すと一番近い敵をロックオンする",
			{ 0.0f, -250.0f },
			1.0f
		);
		break;

	case TutorialStep::Attack:
		m_tutorialText->InitMessage(
			"目標チュートリアルをクリア\n左クリックで攻撃ができる\nコンボがあり３段まで攻撃できる ",
			{ 0.0f, -230.0f },
			1.0f
		);
		break;

	case TutorialStep::Skill:
		m_tutorialText->InitMessage(
			"目標チュートリアルをクリア\nＥキーで強攻撃の突進斬りを使用する\nまた通常攻撃と強攻撃はＳＰゲージを貯ることができる",
			{ 0.0f, -230.0f },
			1.0f
		);
		break;

	case TutorialStep::Dodge:
		m_tutorialText->InitMessage(
			"目標チュートリアルをクリア\n敵は攻撃してきたときに発光する\n発光時に右クリックすると回避を行いＳＰゲージを少し貯める",
			{ 0.0f, -235.0f },
			1.0f
		);
		break;

	case TutorialStep::Ultimate:
		m_tutorialText->InitMessage(
			"目標チュートリアルをクリア\nＳＰゲージがＭＡＸになった時\nＳＰＡＳＥを押すと強力な攻撃が可能",
			{ 0.0f, -250.0f },
			1.0f
		);
		break;
	}

	AddObject(m_tutorialText);

	// 今回の段階を保存
	m_prevTutorialStep = m_tutorialStep;
}