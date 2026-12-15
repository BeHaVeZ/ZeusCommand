[ComponentEditorProps(category: "ZeusCommand", description: "Ring showing the radius of a ZC_SpawnBaseComponent.")]
class ZC_BaseAreaMeshComponentClass : SCR_BaseAreaMeshComponentClass
{
}

class ZC_BaseAreaMeshComponent : SCR_BaseAreaMeshComponent
{
	override float GetRadius()
	{
		ZC_SpawnBaseComponent base = ZC_SpawnBaseComponent.Cast(GetOwner().FindComponent(ZC_SpawnBaseComponent));
		if (!base)
			return 0;

		return base.GetRadius();
	}

	override void EOnInit(IEntity owner)
	{
		GenerateAreaMesh();
	}
}
