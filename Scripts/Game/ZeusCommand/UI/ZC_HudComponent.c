[ComponentEditorProps(category: "ZeusCommand", description: "Game Master HUD: own points, victory points and zone status.")]
class ZC_HudComponentClass : ScriptComponentClass
{
}

class ZC_HudComponent : ScriptComponent
{
	[Attribute("", UIWidgets.ResourceNamePicker, "HUD panel layout", params: "layout")]
	protected ResourceName m_sLayout;

	[Attribute("", UIWidgets.ResourceNamePicker, "Layout of one text entry in the victory and zone lists", params: "layout")]
	protected ResourceName m_sEntryLayout;

	[Attribute("200", UIWidgets.EditBox, "Milliseconds between HUD updates", params: "50 inf")]
	protected int m_iUpdateInterval;

	protected Widget m_wRoot;
	protected TextWidget m_wPoints;
	protected TextWidget m_wCost;
	protected Widget m_wVictory;
	protected Widget m_wZones;
	protected ref array<TextWidget> m_aVictoryEntries = {};
	protected ref array<TextWidget> m_aZoneEntries = {};
	protected Widget m_wSetupPanel;
	protected TextWidget m_wSetupStatus;
	protected TextWidget m_wReadyText;
	protected TextWidget m_wMessage;
	protected ref ZC_HudReadyButtonHandler m_ReadyHandler;
	protected Widget m_wOpponentButton;
	protected TextWidget m_wOpponentText;
	protected ref ZC_HudOpponentButtonHandler m_OpponentHandler;

	protected static const int MESSAGE_DURATION_MS = 5000;

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		if (!GetGame().InPlayMode() || System.IsConsoleApp())
			return;

		GetGame().GetCallqueue().CallLater(Update, m_iUpdateInterval, true);
	}

	override void OnDelete(IEntity owner)
	{
		GetGame().GetCallqueue().Remove(Update);

		if (m_wRoot)
			m_wRoot.RemoveFromHierarchy();

		super.OnDelete(owner);
	}

	protected void Update()
	{
		FactionKey side = ZC_SideAssignmentComponent.GetPlayerSide(-1);
		SCR_EditorManagerEntity editorManager = SCR_EditorManagerEntity.GetInstance();
		bool show = !side.IsEmpty() && editorManager && editorManager.IsOpened();

		if (!show)
		{
			if (m_wRoot)
				m_wRoot.SetVisible(false);

			return;
		}

		if (!m_wRoot && !CreateHud())
			return;

		m_wRoot.SetVisible(true);
		UpdatePoints(side);
		UpdateVictory();
		UpdateZones();
		UpdateCost();
		UpdateSetup();
		UpdateMessage();
	}

	protected bool CreateHud()
	{
		if (m_sLayout.IsEmpty())
			return false;

		m_wRoot = GetGame().GetWorkspace().CreateWidgets(m_sLayout);
		if (!m_wRoot)
		{
			Print("[ZC] Could not create the HUD layout.", LogLevel.ERROR);
			GetGame().GetCallqueue().Remove(Update);
			return false;
		}

		m_wPoints = TextWidget.Cast(m_wRoot.FindAnyWidget("Points"));
		m_wCost = TextWidget.Cast(m_wRoot.FindAnyWidget("Cost"));
		m_wVictory = m_wRoot.FindAnyWidget("Victory");
		m_wZones = m_wRoot.FindAnyWidget("Zones");
		m_wSetupPanel = m_wRoot.FindAnyWidget("SetupPanel");
		m_wSetupStatus = TextWidget.Cast(m_wRoot.FindAnyWidget("SetupStatus"));
		m_wReadyText = TextWidget.Cast(m_wRoot.FindAnyWidget("ReadyText"));
		m_wMessage = TextWidget.Cast(m_wRoot.FindAnyWidget("Message"));

		Widget readyButton = m_wRoot.FindAnyWidget("ReadyButton");
		if (readyButton)
		{
			m_ReadyHandler = new ZC_HudReadyButtonHandler();
			readyButton.AddHandler(m_ReadyHandler);
		}

		m_wOpponentText = TextWidget.Cast(m_wRoot.FindAnyWidget("OpponentText"));
		m_wOpponentButton = m_wRoot.FindAnyWidget("OpponentButton");
		if (m_wOpponentButton)
		{
			m_OpponentHandler = new ZC_HudOpponentButtonHandler();
			m_wOpponentButton.AddHandler(m_OpponentHandler);
		}

		return true;
	}

	protected void UpdatePoints(FactionKey side)
	{
		ZC_SideBudgetComponent budget = ZC_SideBudgetComponent.GetForFaction(side);
		if (!m_wPoints || !budget)
			return;

		m_wPoints.SetTextFormat("%1   %2 / %3   +%4 / %5s", side, budget.GetPoints(), budget.GetMaxPoints(), budget.GetIncome(), budget.GetTickInterval());
		m_wPoints.SetColor(GetFactionColor(side));
	}

	protected void UpdateVictory()
	{
		if (!m_wVictory)
			return;

		array<FactionKey> sides = {};
		ZC_SideBudgetComponent.GetSides(sides);

		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		string target;
		if (match)
			target = " / " + match.GetVictoryScore();

		SetEntryCount(m_aVictoryEntries, m_wVictory, sides.Count());
		foreach (int i, FactionKey side : sides)
		{
			string prefix;
			if (i == 0)
				prefix = "VP   ";

			string suffix = "   ";
			if (i == sides.Count() - 1)
				suffix = target;

			ZC_SideBudgetComponent budget = ZC_SideBudgetComponent.GetForFaction(side);
			m_aVictoryEntries[i].SetText(prefix + side + " " + budget.GetVictoryPoints() + suffix);
			m_aVictoryEntries[i].SetColor(GetFactionColor(side));
		}
	}

	protected void UpdateZones()
	{
		if (!m_wZones)
			return;

		array<ZC_CaptureZone> zones = {};
		ZC_CaptureZone.GetZones(zones);

		SetEntryCount(m_aZoneEntries, m_wZones, zones.Count());
		foreach (int i, ZC_CaptureZone zone : zones)
		{
			string text = zone.GetZoneName();
			Faction capturing = zone.GetCapturingFaction();
			if (capturing)
				text += " " + zone.GetCaptureProgressPercent() + "%";

			if (i < zones.Count() - 1)
				text += "   ";

			Color color = Color.White;
			Faction owner = zone.GetOwningFaction();
			if (owner)
				color = owner.GetFactionColor();

			m_aZoneEntries[i].SetText(text);
			m_aZoneEntries[i].SetColor(color);
		}
	}

	protected void UpdateCost()
	{
		if (!m_wCost)
			return;

		SCR_PlacingEditorComponent placing = SCR_PlacingEditorComponent.Cast(SCR_PlacingEditorComponent.GetInstance(SCR_PlacingEditorComponent));
		ZC_SideBudgetComponent budget;
		int cost;
		if (placing)
			cost = placing.ZC_GetSelectedPrefabCost(budget);

		if (!budget || cost <= 0)
		{
			string stance = GetSelectedStance();
			m_wCost.SetVisible(!stance.IsEmpty());
			m_wCost.SetText(stance);
			m_wCost.SetColor(Color.White);
			return;
		}

		m_wCost.SetVisible(true);
		if (budget.CanAfford(cost))
		{
			m_wCost.SetTextFormat("Cost %1", cost);
			m_wCost.SetColor(Color.White);
		}
		else
		{
			m_wCost.SetTextFormat("Cost %1 - not enough points", cost);
			m_wCost.SetColor(Color.FromRGBA(255, 90, 90, 255));
		}
	}

	protected string GetSelectedStance()
	{
		SCR_BaseEditableEntityFilter filter = SCR_BaseEditableEntityFilter.GetInstance(EEditableEntityState.SELECTED);
		if (!filter)
			return string.Empty;

		set<SCR_EditableEntityComponent> selected = new set<SCR_EditableEntityComponent>();
		filter.GetEntities(selected);

		string result;
		foreach (SCR_EditableEntityComponent entity : selected)
		{
			SCR_AIGroup group = SCR_AIGroup.UST_GetGroupOf(entity);
			if (!group || !ZC_SideAssignmentComponent.CanControlEntity(-1, entity))
				continue;

			string stance = UST_Stances.GetName(group.UST_GetStance());
			if (result.IsEmpty())
				result = stance;
			else if (result != stance)
				return "Stance: Mixed";
		}

		if (result.IsEmpty())
			return string.Empty;

		return "Stance: " + result;
	}

	protected void UpdateSetup()
	{
		if (!m_wSetupPanel)
			return;

		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		bool inSetup = match && match.GetState() == ZC_EMatchState.SETUP;
		m_wSetupPanel.SetVisible(inSetup);
		if (!inSetup)
			return;

		int localPlayerId = SCR_PlayerController.GetLocalPlayerId();
		string text = "SETUP   ";
		if (ZC_SpawnBaseComponent.HasBase(ZC_SideAssignmentComponent.GetPlayerSide(-1)))
			text += "Drag your base to adjust it";
		else
			text += "Place your base: open the browser and search \"Base\"";

		if (match.IsHost(localPlayerId))
		{
			array<ZC_CaptureZone> zones = {};
			ZC_CaptureZone.GetZones(zones);
			text += string.Format(".   Zones %1 (%2-%3): add with \"Capture\"", zones.Count(), match.GetMinZones(), match.GetMaxZones());
		}

		text += ".   Then press Ready.     " + GetReadySummary(match);

		if (m_wSetupStatus)
			m_wSetupStatus.SetText(text);

		if (m_wReadyText)
		{
			if (match.IsPlayerReady(localPlayerId))
				m_wReadyText.SetText("Not ready");
			else
				m_wReadyText.SetText("Ready");
		}

		ZC_OpponentComponent opponent = ZC_OpponentComponent.GetInstance();
		if (m_wOpponentButton)
			m_wOpponentButton.SetVisible(opponent && match.IsHost(localPlayerId) && ZC_OpponentComponent.HasFreeSide());

		if (m_wOpponentText && opponent)
			m_wOpponentText.SetText("Opponent: " + ZC_OpponentComponent.GetDifficultyName(opponent.GetDifficulty()));
	}

	protected string GetReadySummary(ZC_MatchComponent match)
	{
		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);

		string summary;
		foreach (int playerId : players)
		{
			FactionKey side = ZC_SideAssignmentComponent.GetPlayerSide(playerId);
			if (side.IsEmpty())
				continue;

			string baseState = "no base";
			if (ZC_SpawnBaseComponent.HasBase(side))
				baseState = "base";

			string state = "not ready";
			if (match.IsPlayerReady(playerId))
				state = "ready";

			summary += string.Format("%1: %2, %3   ", side, baseState, state);
		}
		return summary;
	}

	protected void UpdateMessage()
	{
		if (!m_wMessage)
			return;

		string message = ZC_PlayerMessages.GetRecentMessage(MESSAGE_DURATION_MS);
		m_wMessage.SetVisible(!message.IsEmpty());
		m_wMessage.SetText(message);
	}

	protected void SetEntryCount(array<TextWidget> entries, Widget parent, int count)
	{
		while (entries.Count() < count)
		{
			TextWidget entry = TextWidget.Cast(GetGame().GetWorkspace().CreateWidgets(m_sEntryLayout, parent));
			if (!entry)
				return;

			entries.Insert(entry);
		}

		while (entries.Count() > count)
		{
			entries[entries.Count() - 1].RemoveFromHierarchy();
			entries.Remove(entries.Count() - 1);
		}
	}

	protected Color GetFactionColor(FactionKey factionKey)
	{
		Faction faction = GetGame().GetFactionManager().GetFactionByKey(factionKey);
		if (!faction)
			return Color.White;

		return faction.GetFactionColor();
	}
}

class ZC_HudReadyButtonHandler : ScriptedWidgetEventHandler
{
	override bool OnClick(Widget w, int x, int y, int button)
	{
		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		if (match)
			ZC_PlayerMessages.RequestReady(!match.IsPlayerReady(SCR_PlayerController.GetLocalPlayerId()));

		return true;
	}
}

class ZC_HudOpponentButtonHandler : ScriptedWidgetEventHandler
{
	override bool OnClick(Widget w, int x, int y, int button)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.ZC_RequestNextDifficulty();

		return true;
	}
}
