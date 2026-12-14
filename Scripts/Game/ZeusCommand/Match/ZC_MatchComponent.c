[ComponentEditorProps(category: "ZeusCommand", description: "Match rules: the victory points a side needs to win.")]
class ZC_MatchComponentClass : ScriptComponentClass
{
}

class ZC_MatchComponent : ScriptComponent
{
	[Attribute("1000", UIWidgets.EditBox, "Victory points a side needs to win the match", params: "1 inf")]
	protected int m_iVictoryScore;

	protected bool m_bEnded;

	protected static ZC_MatchComponent s_Instance;

	static ZC_MatchComponent GetInstance()
	{
		return s_Instance;
	}

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		if (!GetGame().InPlayMode())
			return;

		if (s_Instance)
			Print("[ZC] More than one ZC_MatchComponent in the world; the last one wins.", LogLevel.WARNING);

		s_Instance = this;
	}

	override void OnDelete(IEntity owner)
	{
		if (s_Instance == this)
			s_Instance = null;

		super.OnDelete(owner);
	}

	int GetVictoryScore()
	{
		return m_iVictoryScore;
	}

	bool IsMatchRunning()
	{
		if (m_bEnded)
			return false;

		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		return !gameMode || gameMode.IsRunning();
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
		m_bEnded = true;
		PrintFormat("[ZC] %1 reached %2 victory points and wins the match.", winner, m_iVictoryScore);

		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		FactionManager factionManager = GetGame().GetFactionManager();
		if (!gameMode || !factionManager)
			return;

		int winnerIndex = factionManager.GetFactionIndex(factionManager.GetFactionByKey(winner));
		gameMode.EndGameMode(SCR_GameModeEndData.CreateSimple(EGameOverTypes.ENDREASON_SCORELIMIT, winnerFactionId: winnerIndex));
	}
}
