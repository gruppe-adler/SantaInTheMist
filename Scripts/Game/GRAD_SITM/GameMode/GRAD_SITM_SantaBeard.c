//------------------------------------------------------------------------------------------------
//! Server: Santa gets his beard right after COALITION has dressed him (spawn and re-equip).
//!
//! Not a gearscript entry: there the clothing type is the number of the character's loadout slot,
//! and the beard's slot is added by the Santa mod, so its number depends on the loaded mods. Here
//! the slot is found by its area type.
//!
//! NOT COMPILED YET (written without Workbench).
modded class COA_GearscriptManager
{
	//------------------------------------------------------------------------------------------------
	override void SetEntityGear(IEntity entity, ResourceName resourceNameToScan)
	{
		super.SetEntityGear(entity, resourceNameToScan);

		// The Santa slot: civilian faction, unarmed role.
		if (entity && COA_EntityHelper.DetermineFactionKey(entity) == "CIV" && COA_RoleHelper.ResourceToRole(resourceNameToScan) == COA_EGearRole.UNARMED)
			GRAD_SITM_GiveBeard(entity);
	}

	//------------------------------------------------------------------------------------------------
	protected void GRAD_SITM_GiveBeard(notnull IEntity santa)
	{
		SCR_CharacterInventoryStorageComponent inventory = SCR_CharacterInventoryStorageComponent.Cast(santa.FindComponent(SCR_CharacterInventoryStorageComponent));
		SCR_InventoryStorageManagerComponent inventoryManager = SCR_InventoryStorageManagerComponent.Cast(santa.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!inventory || !inventoryManager)
			return;

		LoadoutSlotInfo slot = inventory.GetSlotFromArea(LoadoutGooglesArea);
		if (!slot)
		{
			Print("GRAD_SITM: Santa has no facewear slot, no beard. Is the Santa mod loaded?", LogLevel.WARNING);
			return;
		}

		if (slot.GetAttachedEntity())
		{
			Print("GRAD_SITM: Santa's facewear slot is taken, no beard.", LogLevel.WARNING);
			return;
		}

		bool spawned = inventoryManager.TrySpawnPrefabToStorage(GRAD_SITM_Assets.SANTA_BEARD, inventory, slot.GetID(), EStoragePurpose.PURPOSE_DEPOSIT);
		if (!spawned)
			spawned = inventoryManager.TrySpawnPrefabToStorage(GRAD_SITM_Assets.SANTA_BEARD, inventory, slot.GetID(), EStoragePurpose.PURPOSE_EQUIPMENT_ATTACHMENT);

		if (spawned)
			Print("GRAD_SITM: Santa got his beard.");
		else
			Print("GRAD_SITM: the beard could not be put on Santa.", LogLevel.WARNING);
	}
}
