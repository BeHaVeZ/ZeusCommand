modded class SCR_EditableEntityComponent
{
	override bool GetVisibleInHierarchy()
	{
		return super.GetVisibleInHierarchy() && !ZC_FogComponent.IsHidden(this);
	}
}
