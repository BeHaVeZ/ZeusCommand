modded class SCR_ContentBrowserEditorComponent
{
	override int GetValidBlackListedLabels(out notnull array<EEditableEntityLabel> validBlackListLabels)
	{
		super.GetValidBlackListedLabels(validBlackListLabels);

		FactionKey playerSide = ZC_SideAssignmentComponent.GetPlayerSide(-1);
		if (playerSide.IsEmpty())
			return validBlackListLabels.Count();

		array<Faction> factions = {};
		GetGame().GetFactionManager().GetFactionsList(factions);

		foreach (Faction faction : factions)
		{
			SCR_Faction scrFaction = SCR_Faction.Cast(faction);
			if (!scrFaction || scrFaction.GetFactionKey() == playerSide)
				continue;

			EEditableEntityLabel label = scrFaction.GetFactionLabel();
			if (!validBlackListLabels.Contains(label))
				validBlackListLabels.Insert(label);
		}

		return validBlackListLabels.Count();
	}
}
