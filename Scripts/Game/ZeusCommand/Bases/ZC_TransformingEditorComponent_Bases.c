modded class SCR_TransformingEditorComponent
{
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	override protected void ConfirmEditingServer(SCR_EditorPreviewParams params, int playerID)
	{
		if (params.Deserialize() && !ZC_CanMoveEditedEntitiesTo(params))
		{
			PrintFormat("[ZC] Player %1 tried to move units outside their base; move refused.", playerID);
			Rpc(ConfirmEditingOwner, false);
			Clean();
			return;
		}

		super.ConfirmEditingServer(params, playerID);
	}

	protected bool ZC_CanMoveEditedEntitiesTo(SCR_EditorPreviewParams params)
	{
		if (!m_aEditedEntities)
			return true;

		vector transform[4];
		params.GetWorldTransform(transform);

		foreach (SCR_EditableEntityComponent entity : m_aEditedEntities)
		{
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
