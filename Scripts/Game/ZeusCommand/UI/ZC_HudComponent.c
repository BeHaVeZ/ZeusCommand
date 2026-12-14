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
			m_wCost.SetVisible(false);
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
