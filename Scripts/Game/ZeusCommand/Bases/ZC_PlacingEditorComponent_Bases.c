modded class SCR_PlacingEditorComponent
{
	protected ResourceName m_sZC_PreviewPrefab;
	protected FactionKey m_sZC_PreviewFactionKey;

	override protected bool CanPlaceEntityServer(IEntityComponentSource editableEntitySource, out EEditableEntityBudget blockingBudget, bool updatePreview, bool showNotification, int prefabID = -1, int playerID = -1, SCR_EditorPreviewParams params = null)
	{
		if (!super.CanPlaceEntityServer(editableEntitySource, blockingBudget, updatePreview, showNotification, prefabID, playerID, params))
			return false;

		if (!params || !editableEntitySource || HasPlacingFlag(EEditorPlacingFlags.CHARACTER_PLAYER))
			return true;

		SCR_EditableEntityUIInfo info = SCR_EditableEntityComponentClass.GetInfo(editableEntitySource);
		if (!info || ZC_IsLocationAllowed(info.GetFactionKey(), params))
			return true;

		if (playerID > -1)
			PrintFormat("[ZC] Player %1 tried to place %2 units outside their base; placement refused.", playerID, info.GetFactionKey());

		return false;
	}

	override bool CanCreateEntity(out ENotification outNotification = -1, inout SCR_EPreviewState previewStateToShow = SCR_EPreviewState.PLACEABLE, SCR_EditorPreviewParams params = null, int prefabID = -1)
	{
		if (!super.CanCreateEntity(outNotification, previewStateToShow, params, prefabID))
			return false;

		if (!params || HasPlacingFlag(EEditorPlacingFlags.CHARACTER_PLAYER))
			return true;

		if (ZC_IsLocationAllowed(ZC_GetSelectedPrefabFactionKey(), params))
			return true;

		previewStateToShow = SCR_EPreviewState.BLOCKED;
		outNotification = ENotification.EDITOR_TRANSFORMING_INCORRECT_POSITION;
		return false;
	}

	protected bool ZC_IsLocationAllowed(FactionKey factionKey, SCR_EditorPreviewParams params)
	{
		if (factionKey.IsEmpty() || !ZC_SideBudgetComponent.GetForFaction(factionKey))
			return true;

		vector transform[4];
		params.GetWorldTransform(transform);
		return ZC_SpawnBaseComponent.CanUseLocation(factionKey, transform[3]);
	}

	protected FactionKey ZC_GetSelectedPrefabFactionKey()
	{
		ResourceName prefab = GetSelectedPrefab();
		if (prefab == m_sZC_PreviewPrefab)
			return m_sZC_PreviewFactionKey;

		m_sZC_PreviewPrefab = prefab;
		m_sZC_PreviewFactionKey = "";

		if (!prefab.IsEmpty())
		{
			SCR_EditableEntityUIInfo info = SCR_EditableEntityUIInfo.ExtractEditableUIInfoFromPrefab(prefab);
			if (info)
				m_sZC_PreviewFactionKey = info.GetFactionKey();
		}

		return m_sZC_PreviewFactionKey;
	}
}
