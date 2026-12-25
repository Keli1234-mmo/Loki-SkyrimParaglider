#pragma once

class LokiParaglider :
	public RE::BSTEventSink<RE::TESMagicEffectApplyEvent>,
	public RE::BSTEventSink<RE::InputEvent*>,
	public REX::TSingleton<LokiParaglider>
{
public:
	RE::BSEventNotifyControl ProcessEvent(const RE::TESMagicEffectApplyEvent* a_event, RE::BSTEventSource<RE::TESMagicEffectApplyEvent>*) override
	{
		if (a_event && NotRevalisGale)
		{
			if (NotRevalisGale->formID == a_event->magicEffect)
			{
				fStart = 0.0f;
				fProgression = 0.0f;
			}
		}

		return RE::BSEventNotifyControl::kContinue;
	}

	RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>*) override
	{
		if (!a_event)
		{
			return RE::BSEventNotifyControl::kContinue;
		}

		auto ui = RE::UI::GetSingleton();
		if (!ui || ui->GameIsPaused() || ui->IsApplicationMenuOpen())
		{
			return RE::BSEventNotifyControl::kContinue;
		}

		auto player = RE::PlayerCharacter::GetSingleton();
		if (!player)
		{
			return RE::BSEventNotifyControl::kContinue;
		}

		auto charController = player->GetCharController();
		if (!charController)
		{
			return RE::BSEventNotifyControl::kContinue;
		}

		auto userEvents = RE::UserEvents::GetSingleton();
		if (!userEvents)
		{
			return RE::BSEventNotifyControl::kContinue;
		}

		for (auto event = *a_event; event; event = event->next)
		{
			if (event->GetEventType() != RE::INPUT_EVENT_TYPE::kButton)
			{
				continue;
			}

			auto button = event->AsButtonEvent();
			if (!button || !button->IsDown())
			{
				continue;
			}

			if (button->QUserEvent() == userEvents->jump)
			{
				// 仅在空中按下跳跃键时切换开伞/收伞，地面按跳跃键保持正常起跳
				if (charController->context.currentState != RE::hkpCharacterStateType::kOnGround)
				{
					bIsActivate = !bIsActivate;
				}
			}
		}

		return RE::BSEventNotifyControl::kContinue;
	}

	static void InstallHooks()
	{
		InstallParagliderWatcher();
		InstallMGEFApplyEventSink();
		InstallProcessEventHook();
	}

	static void InstallInputSink()
	{
		if (auto inputManager = RE::BSInputDeviceManager::GetSingleton())
		{
			inputManager->AddEventSink(LokiParaglider::GetSingleton());
		}
	}

	inline static bool               bIsActivate{ false };
	inline static bool               bIsParagliding{ false };
	inline static float              fFallSpeed{ 0.0f };
	inline static float              fGaleSpeed{ 0.0f };
	inline static float              fStart{ 0.0f };
	inline static float              fProgression{ 0.0f };
	inline static RE::EffectSetting* NotRevalisGale{ nullptr };
	inline static RE::TESObjectMISC* ParagliderForm{ nullptr };

private:
	static void InstallParagliderWatcher()
	{
		REL::Relocation<std::uintptr_t> ActorUpdate{ REL::ID(40447), 0xF5E };

		auto& trampoline = REL::GetTrampoline();
		_Paraglider = trampoline.write_call<5>(ActorUpdate.address(), Paraglider);
	}

	static void InstallMGEFApplyEventSink()
	{
		if (auto ScriptEventSourceHolder = RE::ScriptEventSourceHolder::GetSingleton())
		{
			ScriptEventSourceHolder->AddEventSink<RE::TESMagicEffectApplyEvent>(LokiParaglider::GetSingleton());
		}
	}

	static void InstallProcessEventHook()
	{
		REL::Relocation<std::uintptr_t> target{ RE::VTABLE_SkyrimVM[47] };
		_ProcessEventSRCE = target.write_vfunc(0x01, reinterpret_cast<std::uintptr_t>(ProcessEventSRCE));
	}

	static bool Paraglider(float a_arg1)
	{
		ParagliderLogic();
		return _Paraglider(a_arg1);
	}

	static void ParagliderLogic()
	{
		auto PlayerCharacter = RE::PlayerCharacter::GetSingleton();
		if (!PlayerCharacter)
		{
			return;
		}

		if (!bIsActivate)
		{
			bIsParagliding = false;
			if (PlayerCharacter->NotifyAnimationGraph("EndPara"sv))
			{
				RE::hkVector4 hkv;
				PlayerCharacter->GetCharController()->GetPositionImpl(hkv, false);
				hkv.quad.m128_f32[2] /= 0.0142875f;
				PlayerCharacter->GetCharController()->fallStartHeight = hkv.quad.m128_f32[2];
				PlayerCharacter->GetCharController()->fallTime = 0.0f;
			}

			fStart = 0.0f;
			fProgression = 0.0f;
			return;
		}
		else
		{
			std::int32_t HasParaglider{ 0 };
			PlayerCharacter->GetGraphVariableInt("hasparaglider"sv, HasParaglider);

			if (HasParaglider)
			{
				if (PlayerCharacter->NotifyAnimationGraph("StartPara"sv))
				{
					bIsParagliding = true;
				}

				if (bIsParagliding)
				{
					RE::hkVector4 hkv;
					PlayerCharacter->GetCharController()->GetLinearVelocityImpl(hkv);
					if (fStart == 0.0f)
					{
						fStart = hkv.quad.m128_f32[2];
					}

					bool bHasEffect = PlayerCharacter->HasMagicEffect(NotRevalisGale);

					float fSpeed = bHasEffect ? fGaleSpeed : fFallSpeed;
					float fValue = lerp(fStart, fSpeed, fProgression);
					if (fProgression < 1.00f)
					{
						fProgression += bHasEffect ? 0.01f : 0.025f;
					}

					hkv.quad.m128_f32[2] = fValue;
					PlayerCharacter->GetCharController()->SetLinearVelocityImpl(hkv);
				}

				if (PlayerCharacter->GetCharController()->context.currentState == RE::hkpCharacterStateType::kOnGround)
				{
					bIsActivate = false;
					bIsParagliding = false;
				}
			}
		}
	}

	static RE::BSEventNotifyControl ProcessEventSRCE(const RE::TESSwitchRaceCompleteEvent* a_event, RE::BSTEventSource<RE::TESSwitchRaceCompleteEvent>* a_source)
	{
		if (ParagliderForm)
		{
			if (auto PlayerCharacter = RE::PlayerCharacter::GetSingleton())
			{
				if (PlayerCharacter->GetInventory(
									   [&](RE::TESBoundObject& a_item)
									   {
										   return a_item.formID == ParagliderForm->formID;
									   })
						.size())
				{
					PlayerCharacter->SetGraphVariableInt("hasparaglider"sv, 1);
				}
				else
				{
					PlayerCharacter->SetGraphVariableInt("hasparaglider"sv, 0);
				}
			}
		}

		return _ProcessEventSRCE(a_event, a_source);
	}

private:
	static float lerp(float a, float b, float f)
	{
		return a + f * (b - a);
	}

	inline static REL::Relocation<decltype(Paraglider)> _Paraglider;
	inline static REL::Relocation<decltype(ProcessEventSRCE)> _ProcessEventSRCE;
};
