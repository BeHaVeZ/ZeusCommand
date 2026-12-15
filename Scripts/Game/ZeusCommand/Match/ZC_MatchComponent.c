enum ZC_EMatchState
{
	SETUP,
	RUNNING,
	ENDED
}

[ComponentEditorProps(category: "ZeusCommand", description: "Match rules: setup phase, ready check and the victory points a side needs to win.")]
class ZC_MatchComponentClass : ScriptComponentClass
{
}

class ZC_MatchComponent : ScriptComponent
{
	[Attribute("1000", UIWidgets.EditBox, "Victory points a side needs to win the match", params: "1 inf")]
	protected int m_iVictoryScore;

	[Attribute("1", desc: "Start with a setup phase in which players position bases and zones, then press Ready", category: "Setup")]
	protected bool m_bSetupPhase;

	[Attribute("1000", UIWidgets.EditBox, "Minimum distance in meters between two bases", params: "0 inf", category: "Setup")]
	protected float m_fMinBaseDistance;

	[Attribute("300", UIWidgets.EditBox, "Minimum distance in meters between a base and a zone", params: "0 inf", category: "Setup")]
	protected float m_fMinBaseZoneDistance;

	[Attribute("1", UIWidgets.EditBox, "Minimum number of zones", params: "1 inf", category: "Setup")]
	protected int m_iMinZones;

	[Attribute("7", UIWidgets.EditBox, "Maximum number of zones", params: "1 inf", category: "Setup")]
	protected int m_iMaxZones;

	[RplProp()]
	protected ZC_EMatchState m_eState;

	[RplProp()]
	protected int m_iHostPlayerId;

	[RplProp()]
	protected ref array<int> m_aReadyPlayers = {};

	protected static ZC_MatchComponent s_Instance;

	static ZC_MatchComponent GetInstance()
	{
		return s_Instance;
	}

	static bool IsInSetup()
	{
		return s_Instance && s_Instance.GetState() == ZC_EMatchState.SETUP;
	}

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		if (!GetGame().InPlayMode())
			return;

		if (s_Instance)
			Print("[ZC] More than one ZC_MatchComponent in the world; the last one wins.", LogLevel.WARNING);

		s_Instance = this;

		if (IsProxy())
			return;

		if (!m_bSetupPhase)
			m_eState = ZC_EMatchState.RUNNING;

		GetGame().GetCallqueue().CallLater(InitServer, 0);
	}

	override void OnDelete(IEntity owner)
	{
		if (s_Instance == this)
			s_Instance = null;

		GetGame().GetCallqueue().Remove(InitServer);

		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (gameMode)
		{
			gameMode.GetOnPlayerRegistered().Remove(OnPlayerRegistered);
			gameMode.GetOnPlayerDisconnected().Remove(OnPlayerDisconnected);
		}

		super.OnDelete(owner);
	}

	protected bool IsProxy()
	{
		return RplSession.Mode() == RplMode.Client;
	}

	protected void InitServer()
	{
		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (gameMode)
		{
			gameMode.GetOnPlayerRegistered().Insert(OnPlayerRegistered);
			gameMode.GetOnPlayerDisconnected().Insert(OnPlayerDisconnected);
		}

		int localPlayerId = SCR_PlayerController.GetLocalPlayerId();
		if (localPlayerId > 0)
			SetHost(localPlayerId);
		else
			PickHost();
	}

	protected void OnPlayerRegistered(int playerId)
	{
		if (m_iHostPlayerId <= 0)
			SetHost(playerId);
	}

	protected void OnPlayerDisconnected(int playerId, KickCauseCode cause = KickCauseCode.NONE, int timeout = -1)
	{
		if (m_aReadyPlayers.RemoveItem(playerId))
			Replication.BumpMe();

		if (playerId == m_iHostPlayerId)
		{
			m_iHostPlayerId = 0;
			PickHost(playerId);
		}
	}

	protected void PickHost(int ignoredPlayerId = 0)
	{
		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int playerId : players)
		{
			if (playerId != ignoredPlayerId)
			{
				SetHost(playerId);
				return;
			}
		}
	}

	protected void SetHost(int playerId)
	{
		if (m_iHostPlayerId == playerId)
			return;

		m_iHostPlayerId = playerId;
		Replication.BumpMe();
		PrintFormat("[ZC] Player %1 is the match host.", playerId);
	}

	ZC_EMatchState GetState()
	{
		return m_eState;
	}

	int GetHostPlayerId()
	{
		return m_iHostPlayerId;
	}

	bool IsHost(int playerId)
	{
		return playerId > 0 && playerId == m_iHostPlayerId;
	}

	bool IsPlayerReady(int playerId)
	{
		return m_aReadyPlayers.Contains(playerId);
	}

	int GetVictoryScore()
	{
		return m_iVictoryScore;
	}

	float GetMinBaseDistance()
	{
		return m_fMinBaseDistance;
	}

	float GetMinBaseZoneDistance()
	{
		return m_fMinBaseZoneDistance;
	}

	int GetMinZones()
	{
		return m_iMinZones;
	}

	int GetMaxZones()
	{
		return m_iMaxZones;
	}

	bool IsMatchRunning()
	{
		if (m_eState != ZC_EMatchState.RUNNING)
			return false;

		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		return !gameMode || gameMode.IsRunning();
	}

	void SetPlayerReady(int playerId, bool ready)
	{
		if (IsProxy() || m_eState != ZC_EMatchState.SETUP)
			return;

		if (ready && !m_aReadyPlayers.Contains(playerId))
			m_aReadyPlayers.Insert(playerId);
		else if (!ready)
			m_aReadyPlayers.RemoveItem(playerId);

		Replication.BumpMe();
		if (ready)
			PrintFormat("[ZC] Player %1 is ready.", playerId);
		else
			PrintFormat("[ZC] Player %1 is not ready.", playerId);

		if (ready)
			TryStartMatch(playerId);
	}

	protected void TryStartMatch(int requestingPlayerId)
	{
		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);

		int sidedPlayers;
		foreach (int playerId : players)
		{
			if (ZC_SideAssignmentComponent.GetPlayerSide(playerId).IsEmpty())
				continue;

			sidedPlayers++;
			if (!m_aReadyPlayers.Contains(playerId))
				return;
		}

		if (sidedPlayers == 0)
			return;

		string reason;
		ZC_OpponentComponent opponent = ZC_OpponentComponent.GetInstance();
		if (!ZC_SetupRules.IsLayoutValid(reason) || (opponent && !opponent.PlaceBases_S(reason)))
		{
			m_aReadyPlayers.Clear();
			Replication.BumpMe();
			ZC_PlayerMessages.Notify(requestingPlayerId, "Cannot start: " + reason);
			return;
		}

		m_eState = ZC_EMatchState.RUNNING;
		Replication.BumpMe();
		Print("[ZC] All players are ready; the match starts.");
	}

	void AwardVictoryPoints(FactionKey factionKey, int points)
	{
		if (!IsMatchRunning())
			return;

		ZC_SideBudgetComponent side = ZC_SideBudgetComponent.GetForFaction(factionKey);
		if (!side)
			return;

		side.AddVictoryPoints(points);

		if (side.GetVictoryPoints() >= m_iVictoryScore)
			EndMatch(factionKey);
	}

	protected void EndMatch(FactionKey winner)
	{
		m_eState = ZC_EMatchState.ENDED;
		Replication.BumpMe();
		PrintFormat("[ZC] %1 reached %2 victory points and wins the match.", winner, m_iVictoryScore);

		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		FactionManager factionManager = GetGame().GetFactionManager();
		if (!gameMode || !factionManager)
			return;

		int winnerIndex = factionManager.GetFactionIndex(factionManager.GetFactionByKey(winner));
		gameMode.EndGameMode(SCR_GameModeEndData.CreateSimple(EGameOverTypes.ENDREASON_SCORELIMIT, winnerFactionId: winnerIndex));
	}
}
