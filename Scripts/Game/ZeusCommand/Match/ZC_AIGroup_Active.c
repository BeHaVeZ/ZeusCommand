modded class SCR_AIGroup
{
	// The engine switches off soldiers far from every camera, which would decide battles nobody is watching.
	override void OnAgentAdded(AIAgent child)
	{
		super.OnAgentAdded(child);

		if (child && ZC_MatchComponent.GetInstance() && RplSession.Mode() != RplMode.Client)
			child.PreventMaxLOD();
	}
}
