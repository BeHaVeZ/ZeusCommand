[ComponentEditorProps(category: "ZeusCommand", description: "Editable entity for a base that players position during the setup phase.")]
class ZC_EditableBaseComponentClass : SCR_EditableSystemComponentClass
{
}

class ZC_EditableBaseComponent : SCR_EditableSystemComponent
{
	static bool IsBaseSource(IEntityComponentSource editableEntitySource)
	{
		return editableEntitySource && editableEntitySource.GetClassName().ToType().IsInherited(ZC_EditableBaseComponent);
	}
}

[ComponentEditorProps(category: "ZeusCommand", description: "Editable entity for a capture zone that the host positions during the setup phase.")]
class ZC_EditableZoneComponentClass : SCR_EditableSystemComponentClass
{
}

class ZC_EditableZoneComponent : SCR_EditableSystemComponent
{
	static bool IsZoneSource(IEntityComponentSource editableEntitySource)
	{
		return editableEntitySource && editableEntitySource.GetClassName().ToType().IsInherited(ZC_EditableZoneComponent);
	}
}
