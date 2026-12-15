modded class SCR_TransformingEditorComponent
{
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	override protected void ConfirmEditingServer(SCR_EditorPreviewParams params, int playerID)
	{
		if (params.Deserialize())
		{
			string refusal = ZC_GetMoveRefusal(params, playerID);
			if (!refusal.IsEmpty())
			{
				PrintFormat("[ZC] Player %1: %2; move refused.", playerID, refusal);
				ZC_PlayerMessages.Notify(playerID, refusal);
				Rpc(ConfirmEditingOwner, false);
				Clean();
				return;
			}
		}

		super.ConfirmEditingServer(params, playerID);
	}

	protected string ZC_GetMoveRefusal(SCR_EditorPreviewParams params, int playerID)
	{
		if (!m_aEditedEntities)
			return string.Empty;

		vector transform[4];
		params.GetWorldTransform(transform);

		string reason;
		foreach (SCR_EditableEntityComponent entity : m_aEditedEntities)
		{
			if (!ZC_SetupRules.IsSetupObject(entity))
				continue;

			if (m_aEditedEntities.Count() > 1)
				return "Move bases and zones one at a time";

			if (!ZC_SetupRules.CanEditSetupObject(playerID, entity, reason))
				return reason;

			if (!ZC_SetupRules.IsLayoutValidWith(entity.GetOwner(), transform[3], reason))
				return reason;

			return string.Empty;
		}

		foreach (SCR_EditableEntityComponent entity : m_aEditedEntities)
		{
			if (!ZC_SideAssignmentComponent.CanControlEntity(playerID, entity))
				return "You can only move your own side's units";
		}

		foreach (SCR_EditableEntityComponent entity : m_aEditedEntities)
		{
			if (entity.GetEntityType() == EEditableEntityType.WAYPOINT)
				continue;

			Faction faction = entity.GetFaction();
			if (!faction)
				continue;

			FactionKey factionKey = faction.GetFactionKey();
			if (ZC_SideBudgetComponent.GetForFaction(factionKey) && !ZC_SpawnBaseComponent.CanUseLocation(factionKey, transform[3]))
				return "Units can only be moved inside your base";
		}

		return string.Empty;
	}
}
