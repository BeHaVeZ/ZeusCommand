modded class SCR_BaseActionsEditorComponent
{
	protected static ref array<typename> s_aZC_BlockedActions = {
		SCR_DuplicateContextAction,
		SCR_CopyContextAction,
		SCR_CutContextAction,
		SCR_PasteContextAction,
		SCR_PasteOnOriginalPositionContextAction,
		SCR_CopyAttributesContextAction,
		SCR_PasteAttributesContextAction,
		SCR_ReplaceWithContextAction,
		SCR_OpenAttributeWindowContextAction,
		SCR_HealEntitiesContextAction,
		SCR_RemoveBleedCharacterContextAction,
		SCR_BleedCharacterContextAction,
		SCR_NeutralizeEntityContextAction,
		SCR_LightningContextAction,
		SCR_BombardContextAction,
		SCR_SetFireVehicleContextAction,
		SCR_FuelEntityContextAction,
		SCR_RefuelContextAction,
		SCR_RefillMagazineContextAction,
		SCR_ResupplyContextAction,
		SCR_RemoveWeaponContextAction,
		SCR_BaseRocketPodsContextAction,
		SCR_SpawnCrewContextAction,
		SCR_SpawnOccupantsContextAction,
		SCR_ChooseAndSpawnOccupantsContextAction,
		SCR_SpawnPassengersContextAction,
		SCR_FillVehicleContextAction,
		SCR_TeleportPlayerHereContextAction,
		SCR_DisableSimulationContextAction,
		SCR_EnableSimulationContextAction,
		SCR_KickPlayerContextAction,
		SCR_EndGameToolbarAction,
		SCR_GlobalAttributesToolbarAction,
		SCR_PauseGameTimeToolbarAction,
		SCR_RewindToolbarAction,
		SCR_LoadSessionToolbarAction,
		SCR_NewSessionToolbarAction,
		SCR_SaveSessionToolbarAction,
		SCR_OpenWorldToolbarAction
	};

	protected static ref array<typename> s_aZC_ViewOnlyActions = {
		SCR_FocusHereContextAction,
		SCR_PingContextAction,
		SCR_TeleportCameraContextAction
	};

	override void EvaluateActions(notnull array<SCR_BaseEditorAction> actions, vector cursorWorldPosition, out notnull array<ref SCR_EditorActionData> filteredActions, out int flags = 0)
	{
		super.EvaluateActions(actions, cursorWorldPosition, filteredActions, flags);

		for (int i = filteredActions.Count() - 1; i >= 0; i--)
		{
			if (!ZC_IsActionAllowed(filteredActions[i].GetAction(), m_HoveredEntity, m_SelectedEntities))
				filteredActions.RemoveOrdered(i);
		}
	}

	override protected void ActionPerform(SCR_BaseEditorAction action, SCR_EditableEntityComponent hoveredEntityComponent, set<SCR_EditableEntityComponent> selectedEntityComponents, vector cursorWorldPosition, int flags, int param)
	{
		if (!ZC_IsActionAllowed(action, hoveredEntityComponent, selectedEntityComponents))
		{
			PrintFormat("[ZC] Player %1 tried to use %2; refused.", ZC_GetPlayerID(), action.Type());
			return;
		}

		super.ActionPerform(action, hoveredEntityComponent, selectedEntityComponents, cursorWorldPosition, flags, param);
	}

	override protected void ActionPerformLocal(SCR_BaseEditorAction action, SCR_EditableEntityComponent hoveredEntityComponent, set<SCR_EditableEntityComponent> selectedEntityComponents, vector cursorWorldPosition, int flags, int param)
	{
		if (ZC_IsActionAllowed(action, hoveredEntityComponent, selectedEntityComponents))
			super.ActionPerformLocal(action, hoveredEntityComponent, selectedEntityComponents, cursorWorldPosition, flags, param);
	}

	protected bool ZC_IsActionAllowed(SCR_BaseEditorAction action, SCR_EditableEntityComponent hovered, set<SCR_EditableEntityComponent> selected)
	{
		if (!action || !ZC_SideAssignmentComponent.AreSidesEnforced())
			return true;

		typename actionType = action.Type();
		foreach (typename blocked : s_aZC_BlockedActions)
		{
			if (actionType.IsInherited(blocked))
				return false;
		}

		foreach (typename viewOnly : s_aZC_ViewOnlyActions)
		{
			if (actionType.IsInherited(viewOnly))
				return true;
		}

		int playerID = ZC_GetPlayerID();
		if (ZC_HasSetupObject(hovered, selected))
			return ZC_IsSetupActionAllowed(actionType, playerID, hovered, selected);

		if (!actionType.IsInherited(SCR_BaseCommandAction) && !ZC_SideAssignmentComponent.CanControlEntity(playerID, hovered))
			return false;

		if (selected)
		{
			foreach (SCR_EditableEntityComponent entity : selected)
			{
				if (!ZC_SideAssignmentComponent.CanControlEntity(playerID, entity))
					return false;
			}
		}

		return true;
	}

	protected bool ZC_HasSetupObject(SCR_EditableEntityComponent hovered, set<SCR_EditableEntityComponent> selected)
	{
		if (ZC_SetupRules.IsSetupObject(hovered))
			return true;

		if (selected)
		{
			foreach (SCR_EditableEntityComponent entity : selected)
			{
				if (ZC_SetupRules.IsSetupObject(entity))
					return true;
			}
		}
		return false;
	}

	protected bool ZC_IsSetupActionAllowed(typename actionType, int playerID, SCR_EditableEntityComponent hovered, set<SCR_EditableEntityComponent> selected)
	{
		if (!actionType.IsInherited(SCR_DeleteSelectedContextAction) && !actionType.IsInherited(SCR_DeleteContextAction))
			return false;

		set<SCR_EditableEntityComponent> targets = new set<SCR_EditableEntityComponent>();
		if (hovered)
			targets.Insert(hovered);

		if (selected)
		{
			foreach (SCR_EditableEntityComponent entity : selected)
			{
				targets.Insert(entity);
			}
		}

		string reason;
		foreach (SCR_EditableEntityComponent entity : targets)
		{
			if (!ZC_SetupRules.CanEditSetupObject(playerID, entity, reason))
				return false;
		}

		return true;
	}

	protected int ZC_GetPlayerID()
	{
		SCR_EditorManagerEntity manager = GetManager();
		if (!manager)
			return -1;

		return manager.GetPlayerID();
	}
}
