#pragma once

#include "fnd/NonCopyMovable.h"
#include "fnd/memory.h"

#include "interface/logic/ICommandLine.h"

#include "util/app.h"

namespace HomeCompa::Flibrary {

class CommandLine final : public ICommandLine
{
	NON_COPY_MOVABLE(CommandLine)

public:
	explicit CommandLine(const std::shared_ptr<const Util::IApplication>& application);
	~CommandLine() override;

public:
	[[nodiscard]] const std::filesystem::path& GetInpxDir() const noexcept override;

private:
	struct Impl;
	PropagateConstPtr<Impl> m_impl;
};

} // namespace HomeCompa::Flibrary
