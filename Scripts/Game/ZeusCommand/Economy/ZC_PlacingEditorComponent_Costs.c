modded class SCR_PlacingEditorComponent
{
	protected int m_iZC_PendingCost;
	protected ZC_SideBudgetComponent m_ZC_PendingBudget;
	protected ResourceName m_sZC_CostPrefab;
	protected ref Resource m_ZC_CostResource;
	protected IEntityComponentSource m_ZC_CostSource;

	// Also runs on the client when an asset is selected in the content browser.
	override protected bool CanPlaceEntityServer(IEntityComponentSource editableEntitySource, out EEditableEntityBudget blockingBudget, bool updatePreview, bool showNotification, int prefabID = -1, int playerID = -1, SCR_EditorPreviewParams params = null)
	{
		m_iZC_PendingCost = 0;
		m_ZC_PendingBudget = null;

		if (!super.CanPlaceEntityServer(editableEntitySource, blockingBudget, updatePreview, showNotification, prefabID, playerID, params))
			return false;

		ZC_SideBudgetComponent budget;
		int cost = ZC_GetPlacementCost(editableEntitySource, budget);
		if (!budget || cost <= 0)
			return true;

		if (!budget.CanAfford(cost))
		{
			if (playerID > -1)
				PrintFormat("[ZC] Player %1 cannot afford placement: cost %2, %3 has %4.", playerID, cost, budget.GetFactionKey(), budget.GetPoints());

			return false;
		}

		m_iZC_PendingCost = cost;
		m_ZC_PendingBudget = budget;
		return true;
	}

	override protected void OnBeforeEntityCreatedServer(ResourceName prefab)
	{
		super.OnBeforeEntityCreatedServer(prefab);

		if (m_ZC_PendingBudget && m_iZC_PendingCost > 0)
		{
			if (m_ZC_PendingBudget.TrySpend(m_iZC_PendingCost))
				PrintFormat("[ZC] %1 spent %2 on %3; %4 left.", m_ZC_PendingBudget.GetFactionKey(), m_iZC_PendingCost, prefab, m_ZC_PendingBudget.GetPoints());
		}

		m_iZC_PendingCost = 0;
		m_ZC_PendingBudget = null;
	}

	override bool CanCreateEntity(out ENotification outNotification = -1, inout SCR_EPreviewState previewStateToShow = SCR_EPreviewState.PLACEABLE, SCR_EditorPreviewParams params = null, int prefabID = -1)
	{
		if (!super.CanCreateEntity(outNotification, previewStateToShow, params, prefabID))
			return false;

		ZC_SideBudgetComponent budget;
		int cost = ZC_GetSelectedPrefabCost(budget);
		if (!budget || budget.CanAfford(cost))
			return true;

		previewStateToShow = SCR_EPreviewState.BLOCKED;
		outNotification = ENotification.EDITOR_PLACING_NO_ENOUGH_SUPPLIES;
		return false;
	}

	int ZC_GetSelectedPrefabCost(out ZC_SideBudgetComponent budget)
	{
		budget = null;

		IEntityComponentSource source = ZC_GetSelectedPrefabSource();
		if (!source)
			return 0;

		return ZC_GetPlacementCost(source, budget);
	}

	IEntityComponentSource ZC_GetSelectedPrefabSource()
	{
		ResourceName prefab = GetSelectedPrefab();
		if (prefab.IsEmpty())
			return null;

		if (prefab != m_sZC_CostPrefab)
		{
			m_sZC_CostPrefab = prefab;
			m_ZC_CostResource = Resource.Load(prefab);
			m_ZC_CostSource = SCR_EditableEntityComponentClass.GetEditableEntitySource(m_ZC_CostResource);
		}

		return m_ZC_CostSource;
	}

	protected int ZC_GetPlacementCost(IEntityComponentSource editableEntitySource, out ZC_SideBudgetComponent budget)
	{
		budget = null;

		if (!editableEntitySource || !m_BudgetManager || HasPlacingFlag(EEditorPlacingFlags.CHARACTER_PLAYER))
			return 0;

		SCR_EditableEntityUIInfo info = SCR_EditableEntityComponentClass.GetInfo(editableEntitySource);
		if (!info)
			return 0;

		budget = ZC_SideBudgetComponent.GetForFaction(info.GetFactionKey());
		if (!budget)
			return 0;

		array<ref SCR_EntityBudgetValue> budgetCosts = {};
		m_BudgetManager.GetBudgetCosts(editableEntitySource, budgetCosts);
		return budget.ComputeCost(budgetCosts);
	}
}
