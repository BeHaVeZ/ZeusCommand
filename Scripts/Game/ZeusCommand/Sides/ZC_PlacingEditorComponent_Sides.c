modded class SCR_PlacingEditorComponent
{
	protected int m_iZC_CreatingPlayerID;

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	override protected void CreateEntityServer(SCR_EditorPreviewParams params, RplId prefabID, int playerID, int entityIndex, bool isQueue, array<RplId> recipientIds, bool canBePlayer, RplId holderId)
	{
		if (!ZC_ControlsRecipients(playerID, recipientIds))
		{
			PrintFormat("[ZC] Player %1 tried to command units of the other side; refused.", playerID);
			ZC_PlayerMessages.Notify(playerID, "You can only command your own side's units");
			Rpc(CreateEntityOwner, prefabID, new array<RplId>(), entityIndex, false, false, RplId.Invalid(), 0);
			return;
		}

		m_iZC_CreatingPlayerID = playerID;
		super.CreateEntityServer(params, prefabID, playerID, entityIndex, isQueue, recipientIds, canBePlayer, holderId);
		m_iZC_CreatingPlayerID = 0;
	}

	override protected void OnEntityCreatedServer(array<SCR_EditableEntityComponent> entities)
	{
		super.OnEntityCreatedServer(entities);

		foreach (SCR_EditableEntityComponent entity : entities)
		{
			ZC_SpawnBaseComponent base = ZC_SetupRules.GetBase(entity);
			if (base)
				base.SetSide_S(ZC_SideAssignmentComponent.GetPlayerSide(m_iZC_CreatingPlayerID));
		}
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

		int ownerID = playerID;
		if (ownerID <= 0)
			ownerID = ZC_GetOwnerPlayerID();

		string refusal = ZC_GetPlacementRefusal(editableEntitySource, ownerID, params);
		if (refusal.IsEmpty())
			return true;

		if (playerID > 0)
		{
			PrintFormat("[ZC] Player %1: %2; placement refused.", playerID, refusal);
			ZC_PlayerMessages.Notify(playerID, refusal);
		}

		return false;
	}

	override bool CanCreateEntity(out ENotification outNotification = -1, inout SCR_EPreviewState previewStateToShow = SCR_EPreviewState.PLACEABLE, SCR_EditorPreviewParams params = null, int prefabID = -1)
	{
		if (!super.CanCreateEntity(outNotification, previewStateToShow, params, prefabID))
			return false;

		if (HasPlacingFlag(EEditorPlacingFlags.CHARACTER_PLAYER))
			return true;

		if (ZC_GetPlacementRefusal(ZC_GetSelectedPrefabSource(), ZC_GetOwnerPlayerID(), params).IsEmpty())
			return true;

		previewStateToShow = SCR_EPreviewState.BLOCKED;
		outNotification = ENotification.EDITOR_PLACING_BLOCKED;
		return false;
	}

	protected string ZC_GetPlacementRefusal(IEntityComponentSource editableEntitySource, int playerID, SCR_EditorPreviewParams params)
	{
		if (!editableEntitySource)
			return string.Empty;

		if (ZC_EditableZoneComponent.IsZoneSource(editableEntitySource))
			return ZC_GetZonePlacementRefusal(playerID, params);

		if (ZC_EditableBaseComponent.IsBaseSource(editableEntitySource))
			return ZC_GetBasePlacementRefusal(playerID, params);

		SCR_EditableEntityUIInfo info = SCR_EditableEntityComponentClass.GetInfo(editableEntitySource);
		if (!info)
			return string.Empty;

		FactionKey factionKey = info.GetFactionKey();
		if (factionKey.IsEmpty())
			return string.Empty;

		if (ZC_MatchComponent.IsInSetup())
			return "Units can be placed once the match has started";

		if (!ZC_SideAssignmentComponent.CanPlaceFaction(playerID, factionKey))
			return "You can only place your own side's units";

		return string.Empty;
	}

	protected string ZC_GetZonePlacementRefusal(int playerID, SCR_EditorPreviewParams params)
	{
		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		if (!match || match.GetState() != ZC_EMatchState.SETUP)
			return "Zones can only be added during setup";

		if (!match.IsHost(playerID))
			return "Only the host can add zones";

		vector position;
		if (params)
		{
			vector transform[4];
			params.GetWorldTransform(transform);
			position = transform[3];
		}

		string reason;
		if (!ZC_SetupRules.IsLayoutValidWith(null, position, reason, 1))
			return reason;

		return string.Empty;
	}

	protected string ZC_GetBasePlacementRefusal(int playerID, SCR_EditorPreviewParams params)
	{
		FactionKey side = ZC_SideAssignmentComponent.GetPlayerSide(playerID);
		if (side.IsEmpty())
			return "You need a side to place a base";

		if (ZC_SpawnBaseComponent.HasBase(side))
			return "Your side already has a base";

		vector position;
		if (params)
		{
			vector transform[4];
			params.GetWorldTransform(transform);
			position = transform[3];
		}

		string reason;
		if (!ZC_SetupRules.IsNewBaseValid(side, position, reason))
			return reason;

		return string.Empty;
	}

	protected int ZC_GetOwnerPlayerID()
	{
		SCR_EditorManagerEntity manager = GetManager();
		if (!manager)
			return -1;

		return manager.GetPlayerID();
	}
}
