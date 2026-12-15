modded class SCR_PlacingEditorComponent
{
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	override protected void CreateEntityServer(SCR_EditorPreviewParams params, RplId prefabID, int playerID, int entityIndex, bool isQueue, array<RplId> recipientIds, bool canBePlayer, RplId holderId)
	{
		if (!ZC_ControlsRecipients(playerID, recipientIds))
		{
			PrintFormat("[ZC] Player %1 tried to command units of the other side; refused.", playerID);
			Rpc(CreateEntityOwner, prefabID, new array<RplId>(), entityIndex, false, false, RplId.Invalid(), 0);
			return;
		}

		super.CreateEntityServer(params, prefabID, playerID, entityIndex, isQueue, recipientIds, canBePlayer, holderId);
	}

	protected bool ZC_ControlsRecipients(int playerID, array<RplId> recipientIds)
	{
		if (!recipientIds)
			return true;

		foreach (RplId id : recipientIds)
		{
			SCR_EditableEntityComponent recipient = SCR_EditableEntityComponent.Cast(Replication.FindItem(id));
			if (!ZC_SideAssignmentComponent.CanControlEntity(playerID, recipient))
				return false;
		}
		return true;
	}

	override protected bool CanPlaceEntityServer(IEntityComponentSource editableEntitySource, out EEditableEntityBudget blockingBudget, bool updatePreview, bool showNotification, int prefabID = -1, int playerID = -1, SCR_EditorPreviewParams params = null)
	{
		if (!super.CanPlaceEntityServer(editableEntitySource, blockingBudget, updatePreview, showNotification, prefabID, playerID, params))
			return false;

		if (!editableEntitySource || HasPlacingFlag(EEditorPlacingFlags.CHARACTER_PLAYER))
			return true;

		SCR_EditableEntityUIInfo info = SCR_EditableEntityComponentClass.GetInfo(editableEntitySource);
		if (!info || ZC_SideAssignmentComponent.CanPlaceFaction(playerID, info.GetFactionKey()))
			return true;

		if (playerID > 0)
			PrintFormat("[ZC] Player %1 tried to place %2 units, which is not their side; placement refused.", playerID, info.GetFactionKey());

		return false;
	}

	override bool CanCreateEntity(out ENotification outNotification = -1, inout SCR_EPreviewState previewStateToShow = SCR_EPreviewState.PLACEABLE, SCR_EditorPreviewParams params = null, int prefabID = -1)
	{
		if (!super.CanCreateEntity(outNotification, previewStateToShow, params, prefabID))
			return false;

		if (HasPlacingFlag(EEditorPlacingFlags.CHARACTER_PLAYER))
			return true;

		if (ZC_SideAssignmentComponent.CanPlaceFaction(-1, ZC_GetSelectedPrefabFactionKey()))
			return true;

		previewStateToShow = SCR_EPreviewState.BLOCKED;
		outNotification = ENotification.EDITOR_PLACING_BLOCKED;
		return false;
	}
}
