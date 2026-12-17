//------------------------------------------------------------------------------------------------
//! Santa's clickable choice of a partner (GRAD_SITM_Alliance): the vanilla configurable dialog with
//! the buttons of Configs/UI/GRAD_SITM_PartnerDialog.conf. Needs no key binding. "Later" closes it,
//! the choice stays open and can be opened again at a present (GRAD_SITM_ChoosePartnerAction).
//!
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_PartnerDialog : SCR_ConfigurableDialogUi
{
	protected const float WIDEN_FACTOR = 1.35;   //!< five buttons do not fit the standard width

	//------------------------------------------------------------------------------------------------
	override protected void OnMenuOpen(SCR_ConfigurableDialogUiPreset preset)
	{
		super.OnMenuOpen(preset);
		if (!GetRootWidget() || !Widen(GetRootWidget().GetChildren()))
			Print("GRAD_SITM Alliance: found no width to widen in the partner dialog.", LogLevel.WARNING);

		// The choices have no keys, so their buttons show the name only.
		HideKeyHint("specialforces");
		HideKeyHint("mafia");
		HideKeyHint("rebels");
		HideKeyHint("nobody");
	}

	//------------------------------------------------------------------------------------------------
	//! A button without an action would show a placeholder key picture.
	protected void HideKeyHint(string tag)
	{
		SCR_InputButtonComponent button = FindButton(tag);
		if (!button || !button.GetRootWidget())
			return;

		Widget hint = button.GetRootWidget().FindAnyWidget("InputButtonDisplayRoot");
		if (hint)
			hint.SetVisible(false);
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		super.OnMenuClose();
		GRAD_SITM_Alliance.GetInstance().OnDialogClosed(this);
	}

	//------------------------------------------------------------------------------------------------
	//! Widen the dialog's frame: the first size layout with a fixed width of dialog size.
	protected bool Widen(Widget widget)
	{
		while (widget)
		{
			SizeLayoutWidget size = SizeLayoutWidget.Cast(widget);
			if (size && size.IsWidthOverride() && size.GetWidthOverride() >= 400)
			{
				Print(string.Format("GRAD_SITM Alliance: partner dialog width %1 -> %2.", size.GetWidthOverride(), size.GetWidthOverride() * WIDEN_FACTOR));
				size.SetWidthOverride(size.GetWidthOverride() * WIDEN_FACTOR);
				return true;
			}

			if (Widen(widget.GetChildren()))
				return true;

			widget = widget.GetSibling();
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnButtonPressed(SCR_InputButtonComponent button)
	{
		string tag = GetButtonTag(button);
		super.OnButtonPressed(button);

		GRAD_SITM_ESide side;
		if (tag == "specialforces")
			side = GRAD_SITM_ESide.SPECIAL_FORCES;
		else if (tag == "mafia")
			side = GRAD_SITM_ESide.MAFIA;
		else if (tag == "rebels")
			side = GRAD_SITM_ESide.REBELS;
		else if (tag == "nobody")
			side = GRAD_SITM_ESide.NONE;
		else
			return;   // "Later": the base class closes the dialog

		GRAD_SITM_Alliance.GetInstance().Request(side);
		Close();
	}
}
