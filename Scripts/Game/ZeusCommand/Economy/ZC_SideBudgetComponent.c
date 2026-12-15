[ComponentEditorProps(category: "ZeusCommand", description: "Command points budget of one side. Server-authoritative, replicated to all clients.")]
class ZC_SideBudgetComponentClass : ScriptComponentClass
{
}

class ZC_SideBudgetComponent : ScriptComponent
{
	[Attribute("US", desc: "Faction key of the side that owns this budget (e.g. US, USSR, FIA)")]
	protected FactionKey m_sFactionKey;

	[Attribute("300", UIWidgets.EditBox, "Points the side starts with", params: "0 inf")]
	protected int m_iStartPoints;

	[Attribute("1000", UIWidgets.EditBox, "Maximum points the side can hold. Income above the cap is lost.", params: "1 inf")]
	protected int m_iMaxPoints;

	[Attribute("2", UIWidgets.EditBox, "Base income per tick, before bonuses (e.g. from held zones)", params: "0 inf")]
	protected int m_iBaseIncome;

	[Attribute("1", UIWidgets.EditBox, "Seconds between income ticks", params: "0.1 inf")]
	protected float m_fTickInterval;

	[Attribute("1", desc: "Show a debug window with all budgets (Workbench / diag builds only)")]
	protected bool m_bShowDebug;

	[Attribute("25", UIWidgets.EditBox, "Points per AI budget point (roughly one soldier)", params: "0 inf", category: "Costs")]
	protected int m_iCostPerAI;

	[Attribute("100", UIWidgets.EditBox, "Points per vehicle budget point (vehicles, static weapons)", params: "0 inf", category: "Costs")]
	protected int m_iCostPerVehicle;

	[Attribute("50", UIWidgets.EditBox, "Points per systems budget point (spawn points, artillery strikes, ...)", params: "0 inf", category: "Costs")]
	protected int m_iCostPerSystem;

	[RplProp(onRplName: "OnPointsReplicated")]
	protected int m_iPoints;

	[RplProp()]
	protected int m_iIncome;

	[RplProp()]
	protected int m_iVictoryPoints;

	protected int m_iIncomeBonus;
	protected RplComponent m_RplComponent;
	protected ref ScriptInvokerInt m_OnPointsChanged = new ScriptInvokerInt();

	protected static ref map<FactionKey, ZC_SideBudgetComponent> s_mBudgets = new map<FactionKey, ZC_SideBudgetComponent>();

	static void GetSides(notnull array<FactionKey> outSides)
	{
		outSides.Clear();
		foreach (FactionKey factionKey, ZC_SideBudgetComponent budget : s_mBudgets)
		{
			outSides.Insert(factionKey);
		}
		outSides.Sort();
	}

	static ZC_SideBudgetComponent GetForFaction(FactionKey factionKey)
	{
		return s_mBudgets.Get(factionKey);
	}

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		if (!GetGame().InPlayMode())
			return;

		m_RplComponent = RplComponent.Cast(owner.FindComponent(RplComponent));
		if (!m_RplComponent)
			Print("[ZC] ZC_SideBudgetComponent on " + owner + " has no RplComponent; points will not replicate.", LogLevel.ERROR);

		if (s_mBudgets.Contains(m_sFactionKey))
			Print("[ZC] More than one budget for faction '" + m_sFactionKey + "'; the last one wins.", LogLevel.WARNING);

		s_mBudgets.Set(m_sFactionKey, this);

		if (!IsProxy())
		{
			m_iPoints = Math.ClampInt(m_iStartPoints, 0, m_iMaxPoints);
			m_iIncome = m_iBaseIncome;
			Replication.BumpMe();

			int tickMs = m_fTickInterval * 1000;
			GetGame().GetCallqueue().CallLater(OnIncomeTick, tickMs, true);
		}

#ifdef ENABLE_DIAG
		if (m_bShowDebug)
			GetGame().GetCallqueue().CallLater(DrawDebug, 0, true);
#endif
	}

	override void OnDelete(IEntity owner)
	{
		GetGame().GetCallqueue().Remove(OnIncomeTick);
		GetGame().GetCallqueue().Remove(DrawDebug);

		if (s_mBudgets.Get(m_sFactionKey) == this)
			s_mBudgets.Remove(m_sFactionKey);

		super.OnDelete(owner);
	}

	FactionKey GetFactionKey()
	{
		return m_sFactionKey;
	}

	int GetPoints()
	{
		return m_iPoints;
	}

	int GetMaxPoints()
	{
		return m_iMaxPoints;
	}

	int GetIncome()
	{
		return m_iIncome;
	}

	float GetTickInterval()
	{
		return m_fTickInterval;
	}

	bool CanAfford(int cost)
	{
		return cost <= m_iPoints;
	}

	int ComputeCost(notnull array<ref SCR_EntityBudgetValue> budgetCosts)
	{
		int cost;
		foreach (SCR_EntityBudgetValue budgetValue : budgetCosts)
		{
			switch (budgetValue.GetBudgetType())
			{
				case EEditableEntityBudget.AI:
					cost += budgetValue.GetBudgetValue() * m_iCostPerAI;
					break;

				case EEditableEntityBudget.VEHICLES:
					cost += budgetValue.GetBudgetValue() * m_iCostPerVehicle;
					break;

				case EEditableEntityBudget.SYSTEMS:
					cost += budgetValue.GetBudgetValue() * m_iCostPerSystem;
					break;
			}
		}
		return cost;
	}

	ScriptInvokerInt GetOnPointsChanged()
	{
		return m_OnPointsChanged;
	}

	bool TrySpend(int cost)
	{
		if (IsProxy() || cost < 0 || !CanAfford(cost))
			return false;

		SetPoints(m_iPoints - cost);
		return true;
	}

	void AddPoints(int amount)
	{
		if (IsProxy())
			return;

		SetPoints(m_iPoints + amount);
	}

	int GetVictoryPoints()
	{
		return m_iVictoryPoints;
	}

	void AddVictoryPoints(int points)
	{
		if (IsProxy() || points <= 0)
			return;

		m_iVictoryPoints += points;
		Replication.BumpMe();
	}

	void SetIncomeBonus(int bonus)
	{
		if (IsProxy())
			return;

		m_iIncomeBonus = bonus;
		m_iIncome = m_iBaseIncome + m_iIncomeBonus;
		Replication.BumpMe();
	}

	protected void SetPoints(int points)
	{
		int clamped = Math.ClampInt(points, 0, m_iMaxPoints);
		if (clamped == m_iPoints)
			return;

		m_iPoints = clamped;
		Replication.BumpMe();
		m_OnPointsChanged.Invoke(m_iPoints);
	}

	protected void OnIncomeTick()
	{
		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		if (match && !match.IsMatchRunning())
			return;

		AddPoints(m_iIncome);
	}

	protected void OnPointsReplicated()
	{
		m_OnPointsChanged.Invoke(m_iPoints);
	}

	protected bool IsProxy()
	{
		return m_RplComponent && m_RplComponent.IsProxy();
	}

	protected void DrawDebug()
	{
		if (s_mBudgets.IsEmpty() || s_mBudgets.GetElement(0) != this)
			return;

		string victoryTarget;
		ZC_MatchComponent match = ZC_MatchComponent.GetInstance();
		if (match)
			victoryTarget = " / " + match.GetVictoryScore();

		DbgUI.Begin("ZC Budgets");
		foreach (FactionKey factionKey, ZC_SideBudgetComponent budget : s_mBudgets)
		{
			string line = factionKey + ": " + budget.GetPoints() + " / " + budget.GetMaxPoints() + "  (+" + budget.GetIncome() + " every " + budget.GetTickInterval() + "s)";
			if (budget.GetPoints() >= budget.GetMaxPoints())
				line += "  AT CAP";

			line += "  |  VP " + budget.GetVictoryPoints() + victoryTarget;
			DbgUI.Text(line);
		}
		DbgUI.End();
	}
}
