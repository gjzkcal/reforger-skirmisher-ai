//! 専用サーバーにはプレイヤーがいないので、ケースが選んだ分隊を、プレイヤーの分隊と答える
modded class SCR_AIGroupUtilityComponent
{
	//------------------------------------------------------------------------------------------------
	override bool SKM_IsPlayerSquad()
	{
		SKMT_Case current = SKMT_Runner.GetCurrentCase();
		if (current && m_Owner && current.ActsAsPlayerSquad(m_Owner))
			return true;

		return super.SKM_IsPlayerSquad();
	}
}
