modded class SCR_TransformingEditorComponent
{
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	override protected void ConfirmEditingServer(SCR_EditorPreviewParams params, int playerID)
	{
		if (params.Deserialize())
		{
			string refusal;
			if (!ZC_ControlsEditedEntities(playerID))
				refusal = "units of the other side";
			else if (!ZC_CanMoveEditedEntitiesTo(params))
				refusal = "units outside their base";

			if (!refusal.IsEmpty())
			{
				PrintFormat("[ZC] Player %1 tried to move %2; move refused.", playerID, refusal);
				Rpc(ConfirmEditingOwner, false);
				Clean();
				return;
			}
		}

		super.ConfirmEditingServer(params, playerID);
	}

	protected bool ZC_ControlsEditedEntities(int playerID)
	{
		if (!m_aEditedEntities)
			return true;

		foreach (SCR_EditableEntityComponent entity : m_aEditedEntities)
		{
			Faction faction = entity.GetFaction();
			if (faction && !ZC_SideAssignmentComponent.CanControlFaction(playerID, faction.GetFactionKey()))
				return false;
		}
		return true;
	}

	protected bool ZC_CanMoveEditedEntitiesTo(SCR_EditorPreviewParams params)
	{
		if (!m_aEditedEntities)
			return true;

		vector transform[4];
		params.GetWorldTransform(transform);

		foreach (SCR_EditableEntityComponent entity : m_aEditedEntities)
		{
			if (entity.GetEntityType() == EEditableEntityType.WAYPOINT)
				continue;

			Faction faction = entity.GetFaction();
			if (!faction)
				continue;

			FactionKey factionKey = faction.GetFactionKey();
			if (ZC_SideBudgetComponent.GetForFaction(factionKey) && !ZC_SpawnBaseComponent.CanUseLocation(factionKey, transform[3]))
				return false;
		}
		return true;
	}
}
