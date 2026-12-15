modded class SCR_ContentBrowserEditorComponent
{
	override void FilterEntries()
	{
		super.FilterEntries();

		if (!m_PlacingManagerData)
			return;

		ZC_PlaceCardFirst(SCR_PlacingEditorComponentClass.ZC_ZONE_PREFAB, ZC_CanAddZones());
		ZC_PlaceCardFirst(SCR_PlacingEditorComponentClass.ZC_BASE_PREFAB, ZC_CanAddBase());

		m_iFilteredPrefabIDsCount = m_aFilteredPrefabIDs.Count();
		Event_OnBrowserEntriesFiltered.Invoke();
	}

	// The browser's search only matches localized names, so our plain-text cards are matched here instead.
	protected void ZC_PlaceCardFirst(ResourceName prefab, bool allowed)
	{
		int prefabID = m_PlacingManagerData.GetPrefabID(prefab);
		int index = m_aFilteredPrefabIDs.Find(prefabID);
		if (index >= 0)
			m_aFilteredPrefabIDs.RemoveOrdered(index);

		SCR_EditableEntityUIInfo info = GetInfo(prefabID);
		if (!allowed || !info)
			return;

		string search = GetCurrentSearch();
		if (!search.IsEmpty())
		{
			string name = info.GetName();
			name.ToLower();
			search.ToLower();
			if (!name.Contains(search))
				return;
		}

		m_aFilteredPrefabIDs.InsertAt(prefabID, 0);
	}

	protected bool ZC_CanAddBase()
	{
		FactionKey side = ZC_SideAssignmentComponent.GetPlayerSide(-1);
		return ZC_MatchComponent.GetInstance() && !side.IsEmpty() && !ZC_SpawnBaseComponent.HasBase(side);
	}

	protected bool ZC_CanAddZones()
	{
		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		return match && match.GetState() == ZC_EMatchState.SETUP && match.IsHost(SCR_PlayerController.GetLocalPlayerId());
	}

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
