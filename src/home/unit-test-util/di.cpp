#include "di.h"

namespace HomeCompa::Test {

DI::DI(const std::function<void(Hypodermic::ContainerBuilder& builder, const std::shared_ptr<Hypodermic::Container>& container)>& init)
{
	Hypodermic::ContainerBuilder builder;
	init(builder, m_container);
	m_container = builder.build();
}

DI::~DI()
{
	m_container.reset();
}

}
