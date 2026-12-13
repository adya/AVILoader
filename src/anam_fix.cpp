#include "anam_fix.h"
#include "Patching.h"

namespace anam_fix
{
	/// The game's `ANAM` case in ActorValueInfo's Load lacks a `break` and runs on into the `AVSK` one.
	/// The call that stores the abbreviation is replaced with code that makes it and moves on to the next subrecord.
	struct AnamBreakPatch
	{
		static inline constexpr REL::VariantID     relocation{ 26583, 27251, 0x3F36B0 };
		static inline constexpr REL::VariantOffset offset{ 0x353, 0x344, 0x353 };
		static inline constexpr Signature          signature{ "E8 ?? ?? ?? ?? 49 83 BF 08 01 00 00 00 0F 84 98 00 00 00" };

		static inline std::uintptr_t func;

		struct Code : Xbyak::CodeGenerator
		{
			explicit Code(std::uintptr_t address)
			{
				constexpr std::ptrdiff_t nextSubrecord{ 0xAB };

				Xbyak::Label original;
				Xbyak::Label next;

				call(ptr[rip + original]);
				jmp(ptr[rip + next]);

				L(original);
				dq(func);
				L(next);
				dq(address + nextSubrecord);
			}
		};

		static inline void pre_patch() { logger::debug("Installing ANAM break patch..."); }
		static inline void post_patch() { logger::info("Installed ANAM break patch."); }
	};

	void install()
	{
		stl::install_patch<AnamBreakPatch>();
	}
}
