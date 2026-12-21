//------------------------------------------------------------------------------------------------
//! Every side may get into every car. A vehicle normally takes the faction of whoever sits in it
//! first and refuses (and ejects) anybody whose faction is hostile to that ("Seat hostile"). Santa's
//! side is hostile to the hunters, so a hunter driving made the car off limits to Santa, and the
//! other way round. Here the vehicle never takes a faction, so nothing can be hostile to it; only
//! the occupant count is kept.
//!
//! Side effect: occupied vehicles have no faction, which the replay shows as an empty vehicle.
//!
//! NOT COMPILED YET (written without Workbench).
modded class SCR_VehicleFactionAffiliationComponent
{
	override protected void OnCompartmentEntered(IEntity vehicle, IEntity occupant, BaseCompartmentSlot compartment, bool move)
	{
		if (!SCR_ChimeraCharacter.Cast(occupant))
			return;

		m_iOccupantCount++;
		UpdateOccupantsCount();
	}
}
