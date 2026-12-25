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
				const auto state = charController->context.currentState;
				if (state != RE::hkpCharacterStateType::kOnGround)
				{
					const bool nextActivate = !bIsParagliding;
					REX::WARN("[Input] Jump in air | state={} | bIsParagliding={} | bIsActivate: {} -> {}",
						static_cast<int>(state), bIsParagliding, bIsActivate, nextActivate);
					bIsActivate = nextActivate;
					bLoggedStartReject = false;
					uGroundFrames = 0;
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
	inline static bool               bLoggedStartReject{ false };
	inline static std::uint32_t      uGroundFrames{ 0 };
	inline static float              fFallSpeed{ 0.0f };
	inline static float              fGaleSpeed{ 0.0f };
	inline static float              fStart{ 0.0f };
	inline static float              fProgression{ 0.0f };
	inline static RE::EffectSetting* NotRevalisGale{ nullptr };
	inline static RE::TESObjectMISC* ParagliderForm{ nullptr };

private:
	static void InstallParagliderWatcher()
	{
		REL::Relocation<std::uintptr_t> target{ RE::VTABLE_PlayerCharacter[0] };
		_PlayerUpdate = target.write_vfunc(0xAD, reinterpret_cast<std::uintptr_t>(PlayerUpdate));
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

	static void PlayerUpdate(RE::PlayerCharacter* a_this, float a_delta)
	{
		_PlayerUpdate(a_this, a_delta);
		ParagliderLogic();
	}

	static void ParagliderLogic()
	{
		auto PlayerCharacter = RE::PlayerCharacter::GetSingleton();
		if (!PlayerCharacter)
		{
			return;
		}

		auto charController = PlayerCharacter->GetCharController();
		if (!charController)
		{
			return;
		}

		if (!bIsActivate)
		{
			const bool wasParagliding = bIsParagliding;
			bIsParagliding = false;
			bLoggedStartReject = false;
			uGroundFrames = 0;

			if (PlayerCharacter->NotifyAnimationGraph("EndPara"sv))
			{
				REX::WARN("[Logic] EndPara ACCEPTED | state={}", static_cast<int>(charController->context.currentState));
				RE::hkVector4 hkv;
				charController->GetPositionImpl(hkv, false);
				hkv.quad.m128_f32[2] /= 0.0142875f;
				charController->fallStartHeight = hkv.quad.m128_f32[2];
				charController->fallTime = 0.0f;
			}
			else if (wasParagliding)
			{
				REX::WARN("[Logic] EndPara REJECTED | state={}", static_cast<int>(charController->context.currentState));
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
					if (!bIsParagliding)
					{
						RE::hkVector4 vel;
						charController->GetLinearVelocityImpl(vel);
						REX::WARN("[Logic] StartPara ACCEPTED | state={} | fallTime={} | velZ={}",
							static_cast<int>(charController->context.currentState),
							charController->fallTime,
							vel.quad.m128_f32[2]);
					}
					bIsParagliding = true;
					bLoggedStartReject = false;
				}
				else if (!bIsParagliding && !bLoggedStartReject)
				{
					RE::hkVector4 vel;
					charController->GetLinearVelocityImpl(vel);
					REX::WARN("[Logic] StartPara REJECTED | hasParaglider={} | state={} | fallTime={} | velZ={}",
						HasParaglider,
						static_cast<int>(charController->context.currentState),
						charController->fallTime,
						vel.quad.m128_f32[2]);
					bLoggedStartReject = true;
				}

				if (bIsParagliding)
				{
					// 滑翔期间持续刷新跌落起始高度并限制 fallTime，避免长滑翔触发引擎重置或摔伤
					RE::hkVector4 pos;
					charController->GetPositionImpl(pos, false);
					pos.quad.m128_f32[2] /= 0.0142875f;
					charController->fallStartHeight = pos.quad.m128_f32[2];
					if (charController->fallTime > 0.5f)
					{
						charController->fallTime = 0.5f;
					}

					RE::hkVector4 hkv;
					charController->GetLinearVelocityImpl(hkv);
					if (fStart == 0.0f)
					{
						fStart = hkv.quad.m128_f32[2];
						if (fStart < -10.0f)
						{
							fStart = -10.0f;
						}
					}

					bool bHasEffect = PlayerCharacter->HasMagicEffect(NotRevalisGale);

					float fSpeed = bHasEffect ? fGaleSpeed : fFallSpeed;
					float fValue = lerp(fStart, fSpeed, fProgression);
					if (fProgression < 1.00f)
					{
						fProgression += bHasEffect ? 0.02f : 0.12f;
						if (fProgression > 1.00f)
						{
							fProgression = 1.00f;
						}
					}

					hkv.quad.m128_f32[2] = fValue;
					charController->SetLinearVelocityImpl(hkv);
				}

				if (charController->context.currentState == RE::hkpCharacterStateType::kOnGround)
				{
					++uGroundFrames;
					if (uGroundFrames >= 12)
					{
						REX::WARN("[Logic] Confirmed kOnGround (12 frames) -> reset | wasParagliding={}", bIsParagliding);
						bIsActivate = false;
						bIsParagliding = false;
						bLoggedStartReject = false;
						uGroundFrames = 0;
					}
				}
				else
				{
					uGroundFrames = 0;
				}
			}
			else if (!bLoggedStartReject)
			{
				REX::WARN("[Logic] hasparaglider is 0!");
				bLoggedStartReject = true;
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

	inline static REL::Relocation<decltype(PlayerUpdate)>     _PlayerUpdate;
	inline static REL::Relocation<decltype(ProcessEventSRCE)> _ProcessEventSRCE;
};
