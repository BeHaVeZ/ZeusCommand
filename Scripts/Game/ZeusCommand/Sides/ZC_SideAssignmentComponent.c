[ComponentEditorProps(category: "ZeusCommand", description: "Makes every player a Game Master and puts them on the side with the fewest players.")]
class ZC_SideAssignmentComponentClass : ScriptComponentClass
{
}

class ZC_SideAssignmentComponent : ScriptComponent
{
	[Attribute("1", desc: "Show the local player's side with a switch button (Workbench / diag builds only)")]
	protected bool m_bShowDebug;

	protected string m_sBrowserKey;

	protected static ZC_SideAssignmentComponent s_Instance;

	static FactionKey GetPlayerSide(int playerId)
	{
		if (!s_Instance)
			return "";

		Faction faction;
		if (playerId > 0)
			faction = SCR_FactionManager.SGetPlayerFaction(playerId);
		else
			faction = SCR_FactionManager.SGetLocalPlayerFaction();

		if (!faction)
			return "";

		FactionKey factionKey = faction.GetFactionKey();
		if (!ZC_SideBudgetComponent.GetForFaction(factionKey))
			return "";

		return factionKey;
	}

	static bool HasPlayers(FactionKey side)
	{
		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int playerId : players)
		{
			if (GetPlayerSide(playerId) == side)
				return true;
		}
		return false;
	}

	static bool AreSidesEnforced()
	{
		return s_Instance != null;
	}

	static bool CanControlEntity(int playerId, SCR_EditableEntityComponent entity)
	{
		if (!entity)
			return true;

		Faction faction = entity.GetFaction();
		return !faction || CanControlFaction(playerId, faction.GetFactionKey());
	}

	static bool CanPlaceFaction(int playerId, FactionKey factionKey)
	{
		if (factionKey.IsEmpty())
			return true;

		FactionKey playerSide = GetPlayerSide(playerId);
		return playerSide.IsEmpty() || playerSide == factionKey;
	}

	static bool CanControlFaction(int playerId, FactionKey factionKey)
	{
		if (factionKey.IsEmpty() || !ZC_SideBudgetComponent.GetForFaction(factionKey))
			return true;

		FactionKey playerSide = GetPlayerSide(playerId);
		return playerSide.IsEmpty() || playerSide == factionKey;
	}

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		if (!GetGame().InPlayMode())
			return;

		s_Instance = this;

#ifdef ENABLE_DIAG
		if (m_bShowDebug)
			GetGame().GetCallqueue().CallLater(DrawDebug, 0, true);
#endif

		if (!System.IsConsoleApp())
			GetGame().GetCallqueue().CallLater(CheckLocalSide, 500, true);

		if (IsProxy())
			return;

		GetGame().GetCallqueue().CallLater(InitServer, 0);
	}

	override void OnDelete(IEntity owner)
	{
		if (s_Instance == this)
			s_Instance = null;

		GetGame().GetCallqueue().Remove(DrawDebug);
		GetGame().GetCallqueue().Remove(InitServer);
		GetGame().GetCallqueue().Remove(CheckLocalSide);

		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (gameMode)
			gameMode.GetOnPlayerRegistered().Remove(OnPlayerRegistered);

		SCR_EditorManagerCore core = GetEditorCore();
		if (core)
			core.Event_OnEditorManagerCreatedServer.Remove(OnEditorManagerCreated);

		super.OnDelete(owner);
	}

	protected bool IsProxy()
	{
		return RplSession.Mode() == RplMode.Client;
	}

	protected SCR_EditorManagerCore GetEditorCore()
	{
		return SCR_EditorManagerCore.Cast(SCR_EditorManagerCore.GetInstance(SCR_EditorManagerCore));
	}

	protected void InitServer()
	{
		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (gameMode)
			gameMode.GetOnPlayerRegistered().Insert(OnPlayerRegistered);

		SCR_EditorManagerCore core = GetEditorCore();
		if (core)
			core.Event_OnEditorManagerCreatedServer.Insert(OnEditorManagerCreated);

		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int playerId : players)
		{
			AssignSide(playerId);

			if (core)
			{
				SCR_EditorManagerEntity editorManager = core.GetEditorManager(playerId);
				if (editorManager)
					OnEditorManagerCreated(editorManager);
			}
		}
	}

	protected void CheckLocalSide()
	{
		FactionKey side = GetPlayerSide(-1);
		string browserKey = string.Format("%1|%2", side, ZC_SpawnBaseComponent.HasBase(side));
		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		if (match)
			browserKey += string.Format("|%1|%2", match.GetState(), match.IsHost(SCR_PlayerController.GetLocalPlayerId()));

		if (browserKey == m_sBrowserKey)
			return;

		m_sBrowserKey = browserKey;

		SCR_ContentBrowserEditorComponent browser = SCR_ContentBrowserEditorComponent.Cast(SCR_ContentBrowserEditorComponent.GetInstance(SCR_ContentBrowserEditorComponent));
		if (browser)
			browser.FilterEntries();
	}

	protected void OnPlayerRegistered(int playerId)
	{
		AssignSide(playerId);
	}

	protected void OnEditorManagerCreated(SCR_EditorManagerEntity editorManager)
	{
		int playerId = editorManager.GetPlayerID();
		if (playerId == SCR_PlayerController.GetLocalPlayerId() || !editorManager.IsLimited())
			return;

		SCR_VotingManagerComponent votingManager = SCR_VotingManagerComponent.GetInstance();
		if (!votingManager)
		{
			Print("[ZC] No voting manager; cannot make players Game Masters.", LogLevel.WARNING);
			return;
		}

		votingManager.StartVoting(EVotingType.EDITOR_IN, 0, playerId);
		votingManager.EndVoting(EVotingType.EDITOR_IN, playerId, EVotingOutcome.FORCE_WIN);
	}

	protected void AssignSide(int playerId)
	{
		if (!GetPlayerSide(playerId).IsEmpty())
			return;

		FactionKey side = GetSideWithFewestPlayers(playerId);
		if (!side.IsEmpty())
			SetPlayerSide(playerId, side);
	}

	protected FactionKey GetSideWithFewestPlayers(int ignoredPlayerId)
	{
		array<FactionKey> sides = {};
		ZC_SideBudgetComponent.GetSides(sides);

		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);

		FactionKey best;
		int bestCount = int.MAX;
		foreach (FactionKey side : sides)
		{
			int count;
			foreach (int playerId : players)
			{
				if (playerId != ignoredPlayerId && GetPlayerSide(playerId) == side)
					count++;
			}

			if (count < bestCount)
			{
				best = side;
				bestCount = count;
			}
		}

		return best;
	}

	void SetPlayerSide(int playerId, FactionKey side)
	{
		if (IsProxy())
			return;

		PlayerController controller = GetGame().GetPlayerManager().GetPlayerController(playerId);
		Faction faction = GetGame().GetFactionManager().GetFactionByKey(side);
		if (!controller || !faction)
		{
			Print(string.Format("[ZC] Could not put player %1 on %2.", playerId, side), LogLevel.WARNING);
			return;
		}

		SCR_PlayerFactionAffiliationComponent affiliation = SCR_PlayerFactionAffiliationComponent.Cast(controller.FindComponent(SCR_PlayerFactionAffiliationComponent));
		if (affiliation && affiliation.SetFaction_S(faction))
			PrintFormat("[ZC] Player %1 is now on %2.", playerId, side);
	}

	protected void DrawDebug()
	{
		SCR_EditorManagerEntity editorManager = SCR_EditorManagerEntity.GetInstance();
		if (!editorManager || !editorManager.IsOpened())
			return;

		int playerId = SCR_PlayerController.GetLocalPlayerId();
		FactionKey side = GetPlayerSide(playerId);

		DbgUI.Begin("ZC Side");
		if (side.IsEmpty())
			DbgUI.Text("You: no side");
		else
			DbgUI.Text("You: " + side);

		if (!IsProxy() && DbgUI.Button("Switch side"))
			SetPlayerSide(playerId, GetNextSide(side));

		ZC_FogComponent fog = ZC_FogComponent.GetInstance();
		if (fog && fog.GetView())
		{
			bool revealAll = fog.GetView().IsRevealAll();
			string fogLabel = "Fog: on";
			if (revealAll)
				fogLabel = "Fog: off";

			if (DbgUI.Button(fogLabel))
				fog.GetView().SetRevealAll(!revealAll);
		}

		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		if (match && match.GetState() == ZC_EMatchState.SETUP)
		{
			bool ready = match.IsPlayerReady(playerId);
			string label = "Ready";
			if (ready)
				label = "Not ready";

			if (DbgUI.Button(label))
				ZC_PlayerMessages.RequestReady(!ready);
		}

		DbgUI.End();
	}

	protected FactionKey GetNextSide(FactionKey side)
	{
		array<FactionKey> sides = {};
		ZC_SideBudgetComponent.GetSides(sides);
		if (sides.IsEmpty())
			return "";

		int index = sides.Find(side) + 1;
		return sides[index % sides.Count()];
	}
}
