modded class SCR_PlacingEditorComponent
{
	override protected bool CanPlaceEntityServer(IEntityComponentSource editableEntitySource, out EEditableEntityBudget blockingBudget, bool updatePreview, bool showNotification, int prefabID = -1, int playerID = -1, SCR_EditorPreviewParams params = null)
	{
		if (!super.CanPlaceEntityServer(editableEntitySource, blockingBudget, updatePreview, showNotification, prefabID, playerID, params))
			return false;

		if (!editableEntitySource || HasPlacingFlag(EEditorPlacingFlags.CHARACTER_PLAYER))
			return true;

		SCR_EditableEntityUIInfo info = SCR_EditableEntityComponentClass.GetInfo(editableEntitySource);
		if (!info || ZC_SideAssignmentComponent.CanControlFaction(playerID, info.GetFactionKey()))
			return true;

		if (playerID > 0)
			PrintFormat("[ZC] Player %1 tried to place %2 units for the other side; placement refused.", playerID, info.GetFactionKey());

		return false;
	}

	override bool CanCreateEntity(out ENotification outNotification = -1, inout SCR_EPreviewState previewStateToShow = SCR_EPreviewState.PLACEABLE, SCR_EditorPreviewParams params = null, int prefabID = -1)
	{
		if (!super.CanCreateEntity(outNotification, previewStateToShow, params, prefabID))
			return false;

		if (HasPlacingFlag(EEditorPlacingFlags.CHARACTER_PLAYER))
			return true;

		if (ZC_SideAssignmentComponent.CanControlFaction(-1, ZC_GetSelectedPrefabFactionKey()))
			return true;

		previewStateToShow = SCR_EPreviewState.BLOCKED;
		outNotification = ENotification.EDITOR_PLACING_BLOCKED;
		return false;
	}
}
