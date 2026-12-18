/**
* @file qcd_tr1.cpp
*
* @brief API implementation of Qcd
*/
#include <qcd_api.h>

#include <cstdint>
#include <bit>
#include <utility>
#include <complex>
#include <vector>
#include <random>

#include <cppsim/circuit_optimizer.hpp>
#include <cppsim/gate_factory.hpp>
#include <cppsim/exception.hpp>
#include <cppsim/observable.hpp>

#include "impl/utility.h"
#include "impl/context.h"

#include "sysmem.h"



constexpr QcdContext::CircFlag ALL_CLEAR = 0U;
constexpr QcdContext::CircFlag HAS_CLASSICAL_BRANCH = 1U;








static bool hasDuplication(const qcd_uint* control_list, qcd_uint len) {
	if (len < 2) return false;
	uint32_t bitmap = 0;
	for (qcd_uint i = 0; i < len; ++i) {
		const qcd_uint idx = control_list[i];
		const uint32_t mask = 1U << idx;
		if (bitmap & mask) {
			return true;
		}
		bitmap |= mask;
	}
	return false;
}




qcd_uint qcdQubitCapacity()
{
	size_t space_available = getAvailableMemory() / sizeof(CPPCTYPE);
	auto max_dim = toPowerOf2Down(space_available);
	if (max_dim == 0) return 0;
	qcd_uint max_qubits = std::countr_zero(max_dim);
	return max_qubits;
}


qcd_uint qcdLimitQubitCapacity()
{
	size_t space_available = getTotalSystemMemory() / sizeof(CPPCTYPE);
	auto max_dim = toPowerOf2Down(space_available);
	if (max_dim == 0) return 0;
	qcd_uint max_qubits = std::countr_zero(max_dim);
	return max_qubits;
}


void qcdClearKetBuffer()
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}

	auto& buffer = context->KetBuffer;
	if (!buffer) return;

	buffer.reset(nullptr);
}


void qcdNewCircuit(qcd_uint Circ_width)
{
	constexpr qcd_uint MAX_WIDTH = 32;
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (Circ_width == 0 || Circ_width > MAX_WIDTH) {
		guard.ErrorCode = QCD_INVALID_PARAMETER;
		return;
	}

	context->CircuitWidth = Circ_width;
	context->Segments.clear();
	context->Editing.first = 0;
	context->Editing.second.reset(nullptr);
	context->EditFlag = ALL_CLEAR;
	context->KetBuffer.reset(nullptr);
	context->Observables.clear();
}


qcd_uint qcdCurrentCircuitWidth()
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return 0;
	}

	return context->CircuitWidth;
}


void qcdNewSegment(qcd_uint* Segment_handle)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		*Segment_handle = 0;
		return;
	}

	try {
		context->Editing.second = std::make_unique<QuantumCircuit>(context->CircuitWidth);
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
		*Segment_handle = 0;
		return;
	}

	context->Editing.first = guard.newResourceID();
	context->EditFlag = ALL_CLEAR;
	*Segment_handle = context->Editing.first;
}


void qcdSubmitSegment(qcd_bool Enable_optimizer)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}

	const uint64_t cur_flag = context->EditFlag;
	if (Enable_optimizer == QCD_TRUE && (cur_flag & HAS_CLASSICAL_BRANCH) == 0) {
		QuantumCircuitOptimizer optimizer;
		optimizer.optimize(context->Editing.second.get());
	}
	context->Segments.insert_or_assign(
		context->Editing.first,
		std::move(context->Editing.second)
	);
	context->Editing.first = 0;
	context->EditFlag = ALL_CLEAR;
}


void qcdDeleteSegment(qcd_uint Segment_handle)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}

	if (context->Segments.erase(Segment_handle) == 0) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}
}


void qcdGate(qcd_enum Gate_type, qcd_uint Target_qubit)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}

	ClsOneQubitGate* new_gate = nullptr;
	try {
		switch (Gate_type) {
		case QCD_Id:
			new_gate = gate::Identity(Target_qubit);
			break;
		case QCD_H:
			new_gate = gate::H(Target_qubit);
			break;
		case QCD_X:
			new_gate = gate::X(Target_qubit);
			break;
		case QCD_Y:
			new_gate = gate::Y(Target_qubit);
			break;
		case QCD_Z:
			new_gate = gate::Z(Target_qubit);
			break;
		case QCD_sqrtX:
			new_gate = gate::sqrtX(Target_qubit);
			break;
		case QCD_sqrtXdag:
			new_gate = gate::sqrtXdag(Target_qubit);
			break;
		case QCD_sqrtY:
			new_gate = gate::sqrtY(Target_qubit);
			break;
		case QCD_sqrtYdag:
			new_gate = gate::sqrtYdag(Target_qubit);
			break;
		case QCD_S:
			new_gate = gate::S(Target_qubit);
			break;
		case QCD_T:
			new_gate = gate::T(Target_qubit);
			break;
		case QCD_Sdag:
			new_gate = gate::Sdag(Target_qubit);
			break;
		case QCD_Tdag:
			new_gate = gate::Tdag(Target_qubit);
			break;
		default:
			guard.ErrorCode = QCD_INVALID_GATE_TYPE;
			return;
		}
		auto& circ = context->Editing.second;
		circ->add_gate(new_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (new_gate) delete new_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdControlGate(
	qcd_enum Gate_type,
	qcd_uint Target_qubit,
	qcd_uint Control_qubit,
	qcd_bool Control_value
)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}
	if (Target_qubit == Control_qubit) {
		guard.ErrorCode = QCD_CONTROL_TARGET_COINCIDE;
		return;
	}
	if (Control_value != QCD_TRUE && Control_value != QCD_FALSE) {
		guard.ErrorCode = QCD_INVALID_PARAMETER;
		return;
	}

	QuantumGateMatrix* new_cgate = nullptr;
	try {
		auto& circ = context->Editing.second;
		std::unique_ptr<ClsOneQubitGate> new_gate{};
		switch (Gate_type) {
		case QCD_Id:
			new_gate.reset(gate::Identity(Target_qubit));
			break;
		case QCD_H:
			new_gate.reset(gate::H(Target_qubit));
			break;
		case QCD_X:
			new_gate.reset(gate::X(Target_qubit));
			break;
		case QCD_Y:
			new_gate.reset(gate::Y(Target_qubit));
			break;
		case QCD_Z:
			new_gate.reset(gate::Z(Target_qubit));
			break;
		case QCD_sqrtX:
			new_gate.reset(gate::sqrtX(Target_qubit));
			break;
		case QCD_sqrtXdag:
			new_gate.reset(gate::sqrtXdag(Target_qubit));
			break;
		case QCD_sqrtY:
			new_gate.reset(gate::sqrtY(Target_qubit));
			break;
		case QCD_sqrtYdag:
			new_gate.reset(gate::sqrtYdag(Target_qubit));
			break;
		case QCD_S:
			new_gate.reset(gate::S(Target_qubit));
			break;
		case QCD_T:
			new_gate.reset(gate::T(Target_qubit));
			break;
		case QCD_Sdag:
			new_gate.reset(gate::Sdag(Target_qubit));
			break;
		case QCD_Tdag:
			new_gate.reset(gate::Tdag(Target_qubit));
			break;
		default:
			guard.ErrorCode = QCD_INVALID_GATE_TYPE;
			return;
		}
		new_cgate = gate::to_matrix_gate(new_gate.get());
		new_cgate->add_control_qubit(Control_qubit, Control_value);
		circ->add_gate(new_cgate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (new_cgate) delete new_cgate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdMultiControlGate(
	qcd_enum Gate_type,
	qcd_uint Target_qubit,
	const qcd_uint* Control_qubits,
	const qcd_bool* Control_values,
	qcd_uint Ctrl_list_len
)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}
	if (Control_qubits == nullptr || Control_values == nullptr) {
		guard.ErrorCode = QCD_NULL_POINTER;
		return;
	}
	if (hasDuplication(Control_qubits, Ctrl_list_len)) {
		guard.ErrorCode = QCD_DUPLICATED_QUBITS;
		return;
	}

	QuantumGateMatrix* new_cgate = nullptr;
	try {
		std::unique_ptr<ClsOneQubitGate> new_gate{};
		switch (Gate_type) {
		case QCD_Id:
			new_gate.reset(gate::Identity(Target_qubit));
			break;
		case QCD_H:
			new_gate.reset(gate::H(Target_qubit));
			break;
		case QCD_X:
			new_gate.reset(gate::X(Target_qubit));
			break;
		case QCD_Y:
			new_gate.reset(gate::Y(Target_qubit));
			break;
		case QCD_Z:
			new_gate.reset(gate::Z(Target_qubit));
			break;
		case QCD_sqrtX:
			new_gate.reset(gate::sqrtX(Target_qubit));
			break;
		case QCD_sqrtXdag:
			new_gate.reset(gate::sqrtXdag(Target_qubit));
			break;
		case QCD_sqrtY:
			new_gate.reset(gate::sqrtY(Target_qubit));
			break;
		case QCD_sqrtYdag:
			new_gate.reset(gate::sqrtYdag(Target_qubit));
			break;
		case QCD_S:
			new_gate.reset(gate::S(Target_qubit));
			break;
		case QCD_T:
			new_gate.reset(gate::T(Target_qubit));
			break;
		case QCD_Sdag:
			new_gate.reset(gate::Sdag(Target_qubit));
			break;
		case QCD_Tdag:
			new_gate.reset(gate::Tdag(Target_qubit));
			break;
		default:
			guard.ErrorCode = QCD_INVALID_GATE_TYPE;
			return;
		}
		new_cgate = gate::to_matrix_gate(new_gate.get());
		for (qcd_uint i = 0; i < Ctrl_list_len; ++i) {
			if (Target_qubit == Control_qubits[i]) {
				guard.ErrorCode = QCD_CONTROL_TARGET_COINCIDE;
				if (new_cgate) delete new_cgate;
				return;
			}
			if (Control_values[i] != QCD_TRUE && Control_values[i] != QCD_FALSE) {
				guard.ErrorCode = QCD_INVALID_PARAMETER;
				if (new_cgate) delete new_cgate;
				return;
			}
			new_cgate->add_control_qubit(Control_qubits[i], Control_values[i]);
		}
		auto& circ = context->Editing.second;
		circ->add_gate(new_cgate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (new_cgate) delete new_cgate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdRotationGate(
	qcd_enum Gate_type,
	qcd_uint Target_qubit,
	double Angle
)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}

	ClsOneQubitRotationGate* new_gate = nullptr;
	try {
		switch (Gate_type) {
		case QCD_RX:
			new_gate = gate::RX(Target_qubit, Angle);
			break;
		case QCD_RY:
			new_gate = gate::RY(Target_qubit, Angle);
			break;
		case QCD_RZ:
			new_gate = gate::RZ(Target_qubit, Angle);
			break;
		case QCD_InvRX:
			new_gate = gate::RotX(Target_qubit, Angle);
			break;
		case QCD_InvRY:
			new_gate = gate::RotY(Target_qubit, Angle);
			break;
		case QCD_InvRZ:
			new_gate = gate::RotZ(Target_qubit, Angle);
			break;
		default:
			guard.ErrorCode = QCD_INVALID_GATE_TYPE;
			return;
		}
		auto& circ = context->Editing.second;
		circ->add_gate(new_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (new_gate) delete new_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdControlRotationGate(
	qcd_enum Gate_type,
	qcd_uint Target_qubit,
	double Angle,
	qcd_uint Control_qubit,
	qcd_bool Control_value
)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}
	if (Target_qubit == Control_qubit) {
		guard.ErrorCode = QCD_CONTROL_TARGET_COINCIDE;
		return;
	}
	if (Control_value != QCD_TRUE && Control_value != QCD_FALSE) {
		guard.ErrorCode = QCD_INVALID_PARAMETER;
		return;
	}

	QuantumGateMatrix* new_cgate = nullptr;
	try {
		std::unique_ptr<ClsOneQubitRotationGate> new_gate{};
		switch (Gate_type) {
		case QCD_RX:
			new_gate.reset(gate::RX(Target_qubit, Angle));
			break;
		case QCD_RY:
			new_gate.reset(gate::RY(Target_qubit, Angle));
			break;
		case QCD_RZ:
			new_gate.reset(gate::RZ(Target_qubit, Angle));
			break;
		case QCD_InvRX:
			new_gate.reset(gate::RotX(Target_qubit, Angle));
			break;
		case QCD_InvRY:
			new_gate.reset(gate::RotY(Target_qubit, Angle));
			break;
		case QCD_InvRZ:
			new_gate.reset(gate::RotZ(Target_qubit, Angle));
			break;
		default:
			guard.ErrorCode = QCD_INVALID_GATE_TYPE;
			return;
		}
		new_cgate = gate::to_matrix_gate(new_gate.get());
		new_cgate->add_control_qubit(Control_qubit, Control_value);
		auto& circ = context->Editing.second;
		circ->add_gate(new_cgate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (new_cgate) delete new_cgate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdMultiControlRotationGate(
	qcd_enum Gate_type,
	qcd_uint Target_qubit,
	double Angle,
	const qcd_uint* Control_qubits,
	const qcd_bool* Control_values,
	qcd_uint Ctrl_list_len
)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}
	if (Control_qubits == nullptr || Control_values == nullptr) {
		guard.ErrorCode = QCD_NULL_POINTER;
		return;
	}
	if (hasDuplication(Control_qubits, Ctrl_list_len)) {
		guard.ErrorCode = QCD_DUPLICATED_QUBITS;
		return;
	}

	QuantumGateMatrix* new_cgate = nullptr;
	try {
		std::unique_ptr<ClsOneQubitRotationGate> new_gate{};
		switch (Gate_type) {
		case QCD_RX:
			new_gate.reset(gate::RX(Target_qubit, Angle));
			break;
		case QCD_RY:
			new_gate.reset(gate::RY(Target_qubit, Angle));
			break;
		case QCD_RZ:
			new_gate.reset(gate::RZ(Target_qubit, Angle));
			break;
		case QCD_InvRX:
			new_gate.reset(gate::RotX(Target_qubit, Angle));
			break;
		case QCD_InvRY:
			new_gate.reset(gate::RotY(Target_qubit, Angle));
			break;
		case QCD_InvRZ:
			new_gate.reset(gate::RotZ(Target_qubit, Angle));
			break;
		default:
			guard.ErrorCode = QCD_INVALID_GATE_TYPE;
			return;
		}
		new_cgate = gate::to_matrix_gate(new_gate.get());
		for (qcd_uint i = 0; i < Ctrl_list_len; ++i) {
			if (Target_qubit == Control_qubits[i]) {
				guard.ErrorCode = QCD_CONTROL_TARGET_COINCIDE;
				if (new_cgate) delete new_cgate;
				return;
			}
			if (Control_values[i] != QCD_TRUE && Control_values[i] != QCD_FALSE) {
				guard.ErrorCode = QCD_INVALID_PARAMETER;
				if (new_cgate) delete new_cgate;
				return;
			}
			new_cgate->add_control_qubit(Control_qubits[i], Control_values[i]);
		}
		auto& circ = context->Editing.second;
		circ->add_gate(new_cgate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (new_cgate) delete new_cgate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdSwapGate(qcd_uint Target_qubit1, qcd_uint Target_qubit2)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}

	ClsTwoQubitGate* sawp_gate = nullptr;
	try {
		sawp_gate = gate::SWAP(Target_qubit1, Target_qubit2);
		auto& circ = context->Editing.second;
		circ->add_gate(sawp_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (sawp_gate) delete sawp_gate;
	}
	catch (DuplicatedQubitIndexException) {
		guard.ErrorCode = QCD_DUPLICATED_QUBITS;
		if (sawp_gate) delete sawp_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdCNOTGate(qcd_uint Target_qubit, qcd_uint Control_qubit)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}

	ClsOneControlOneTargetGate* cnot_gate = nullptr;
	try {
		cnot_gate = gate::CNOT(Control_qubit, Target_qubit);
		auto& circ = context->Editing.second;
		circ->add_gate(cnot_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (cnot_gate) delete cnot_gate;
	}
	catch (InvalidControlQubitException) {
		guard.ErrorCode = QCD_CONTROL_TARGET_COINCIDE;
		if (cnot_gate) delete cnot_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdCZGate(qcd_uint Target_qubit, qcd_uint Control_qubit)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}

	ClsOneControlOneTargetGate* cz_gate = nullptr;
	try {
		cz_gate = gate::CZ(Control_qubit, Target_qubit);
		auto& circ = context->Editing.second;
		circ->add_gate(cz_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (cz_gate) delete cz_gate;
	}
	catch (InvalidControlQubitException) {
		guard.ErrorCode = QCD_CONTROL_TARGET_COINCIDE;
		if (cz_gate) delete cz_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdToffoliGate(
	qcd_uint Target_qubit,
	qcd_uint Control_qubit1,
	qcd_uint Control_qubit2
)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}
	if (Target_qubit == Control_qubit1 || Target_qubit == Control_qubit2) {
		guard.ErrorCode = QCD_CONTROL_TARGET_COINCIDE;
		return;
	}
	if (Control_qubit1 == Control_qubit2) {
		guard.ErrorCode = QCD_DUPLICATED_QUBITS;
		return;
	}

	QuantumGateMatrix* tfl_gate = nullptr;
	try {
		std::unique_ptr<ClsOneQubitGate> x_gate(gate::X(Target_qubit));
		tfl_gate = gate::to_matrix_gate(x_gate.get());
		tfl_gate->add_control_qubit(Control_qubit1, QCD_TRUE);
		tfl_gate->add_control_qubit(Control_qubit2, QCD_TRUE);
		auto& circ = context->Editing.second;
		circ->add_gate(tfl_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (tfl_gate) delete tfl_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdU1Gate(qcd_uint Target_qubit, double Lambda)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}

	QuantumGateMatrix* u1_gate = nullptr;
	try {
		u1_gate = gate::U1(Target_qubit, Lambda);
		auto& circ = context->Editing.second;
		circ->add_gate(u1_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (u1_gate) delete u1_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdU2Gate(qcd_uint Target_qubit, double Phi, double Lambda)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}

	QuantumGateMatrix* u2_gate = nullptr;
	try {
		u2_gate = gate::U2(Target_qubit, Phi, Lambda);
		auto& circ = context->Editing.second;
		circ->add_gate(u2_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (u2_gate) delete u2_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdU3Gate(qcd_uint Target_qubit, double Theta, double Phi, double Lambda)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}

	QuantumGateMatrix* u3_gate = nullptr;
	try {
		u3_gate = gate::U3(Target_qubit, Theta, Phi, Lambda);
		auto& circ = context->Editing.second;
		circ->add_gate(u3_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (u3_gate) delete u3_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdControlU1Gate(
	qcd_uint Target_qubit,
	double Lambda,
	qcd_uint Control_qubit,
	qcd_bool Control_value
)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}
	if (Target_qubit == Control_qubit) {
		guard.ErrorCode = QCD_CONTROL_TARGET_COINCIDE;
		return;
	}
	if (Control_value != QCD_TRUE && Control_value != QCD_FALSE) {
		guard.ErrorCode = QCD_INVALID_PARAMETER;
		return;
	}

	QuantumGateMatrix* cu1_gate = nullptr;
	try {
		auto& circ = context->Editing.second;
		cu1_gate = gate::U1(Target_qubit, Lambda);
		cu1_gate->add_control_qubit(Control_qubit, Control_value);
		circ->add_gate(cu1_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (cu1_gate) delete cu1_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdControlU2Gate(
	qcd_uint Target_qubit,
	double Phi,
	double Lambda,
	qcd_uint Control_qubit,
	qcd_bool Control_value
)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}
	if (Target_qubit == Control_qubit) {
		guard.ErrorCode = QCD_CONTROL_TARGET_COINCIDE;
		return;
	}
	if (Control_value != QCD_TRUE && Control_value != QCD_FALSE) {
		guard.ErrorCode = QCD_INVALID_PARAMETER;
		return;
	}

	QuantumGateMatrix* cu2_gate = nullptr;
	try {
		auto& circ = context->Editing.second;
		cu2_gate = gate::U2(Target_qubit, Phi, Lambda);
		cu2_gate->add_control_qubit(Control_qubit, Control_value);
		circ->add_gate(cu2_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (cu2_gate) delete cu2_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdControlU3Gate(
	qcd_uint Target_qubit,
	double Theta,
	double Phi,
	double Lambda,
	qcd_uint Control_qubit,
	qcd_bool Control_value
)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}
	if (Target_qubit == Control_qubit) {
		guard.ErrorCode = QCD_CONTROL_TARGET_COINCIDE;
		return;
	}
	if (Control_value != QCD_TRUE && Control_value != QCD_FALSE) {
		guard.ErrorCode = QCD_INVALID_PARAMETER;
		return;
	}

	QuantumGateMatrix* cu3_gate = nullptr;
	try {
		auto& circ = context->Editing.second;
		cu3_gate = gate::U3(Target_qubit, Theta, Phi, Lambda);
		cu3_gate->add_control_qubit(Control_qubit, Control_value);
		circ->add_gate(cu3_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (cu3_gate) delete cu3_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdMultiControlU1Gate(
	qcd_uint Target_qubit,
	double Lambda,
	const qcd_uint* Control_qubits,
	const qcd_bool* Control_values,
	qcd_uint Ctrl_list_len
)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}
	if (Control_qubits == nullptr || Control_values == nullptr) {
		guard.ErrorCode = QCD_NULL_POINTER;
		return;
	}
	if (hasDuplication(Control_qubits, Ctrl_list_len)) {
		guard.ErrorCode = QCD_DUPLICATED_QUBITS;
		return;
	}

	QuantumGateMatrix* cu1_gate = nullptr;
	try {
		auto& circ = context->Editing.second;
		cu1_gate = gate::U1(Target_qubit, Lambda);
		for (qcd_uint i = 0; i < Ctrl_list_len; ++i) {
			if (Target_qubit == Control_qubits[i]) {
				guard.ErrorCode = QCD_CONTROL_TARGET_COINCIDE;
				if (cu1_gate) delete cu1_gate;
				return;
			}
			if (Control_values[i] != QCD_TRUE && Control_values[i] != QCD_FALSE) {
				guard.ErrorCode = QCD_INVALID_PARAMETER;
				if (cu1_gate) delete cu1_gate;
				return;
			}
			cu1_gate->add_control_qubit(Control_qubits[i], Control_values[i]);
		}
		circ->add_gate(cu1_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (cu1_gate) delete cu1_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdMultiControlU2Gate(
	qcd_uint Target_qubit,
	double Phi,
	double Lambda,
	const qcd_uint* Control_qubits,
	const qcd_bool* Control_values,
	qcd_uint Ctrl_list_len
)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}
	if (Control_qubits == nullptr || Control_values == nullptr) {
		guard.ErrorCode = QCD_NULL_POINTER;
		return;
	}
	if (hasDuplication(Control_qubits, Ctrl_list_len)) {
		guard.ErrorCode = QCD_DUPLICATED_QUBITS;
		return;
	}

	QuantumGateMatrix* cu2_gate = nullptr;
	try {
		auto& circ = context->Editing.second;
		cu2_gate = gate::U2(Target_qubit, Phi, Lambda);
		for (qcd_uint i = 0; i < Ctrl_list_len; ++i) {
			if (Target_qubit == Control_qubits[i]) {
				guard.ErrorCode = QCD_CONTROL_TARGET_COINCIDE;
				if (cu2_gate) delete cu2_gate;
				return;
			}
			if (Control_values[i] != QCD_TRUE && Control_values[i] != QCD_FALSE) {
				guard.ErrorCode = QCD_INVALID_PARAMETER;
				if (cu2_gate) delete cu2_gate;
				return;
			}
			cu2_gate->add_control_qubit(Control_qubits[i], Control_values[i]);
		}
		circ->add_gate(cu2_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (cu2_gate) delete cu2_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdMultiControlU3Gate(
	qcd_uint Target_qubit,
	double Theta,
	double Phi,
	double Lambda,
	const qcd_uint* Control_qubits,
	const qcd_bool* Control_values,
	qcd_uint Ctrl_list_len
)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}
	if (Control_qubits == nullptr || Control_values == nullptr) {
		guard.ErrorCode = QCD_NULL_POINTER;
		return;
	}
	if (hasDuplication(Control_qubits, Ctrl_list_len)) {
		guard.ErrorCode = QCD_DUPLICATED_QUBITS;
		return;
	}

	QuantumGateMatrix* cu3_gate = nullptr;
	try {
		auto& circ = context->Editing.second;
		cu3_gate = gate::U3(Target_qubit, Theta, Phi, Lambda);
		for (qcd_uint i = 0; i < Ctrl_list_len; ++i) {
			if (Target_qubit == Control_qubits[i]) {
				guard.ErrorCode = QCD_CONTROL_TARGET_COINCIDE;
				if (cu3_gate) delete cu3_gate;
				return;
			}
			if (Control_values[i] != QCD_TRUE && Control_values[i] != QCD_FALSE) {
				guard.ErrorCode = QCD_INVALID_PARAMETER;
				if (cu3_gate) delete cu3_gate;
				return;
			}
			cu3_gate->add_control_qubit(Control_qubits[i], Control_values[i]);
		}
		circ->add_gate(cu3_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (cu3_gate) delete cu3_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdPauliGate(
	const qcd_enum* Pauli_ids,
	const qcd_uint* Target_qubits,
	qcd_uint Target_list_len
)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}
	if (Pauli_ids == nullptr || Target_qubits == nullptr) {
		guard.ErrorCode = QCD_NULL_POINTER;
		return;
	}
	for (qcd_uint i = 0; i < Target_list_len; ++i) {
		if (Pauli_ids[i] != QCD_Pauli_I &&
			Pauli_ids[i] != QCD_Pauli_X &&
			Pauli_ids[i] != QCD_Pauli_Y &&
			Pauli_ids[i] != QCD_Pauli_Z
			) {
			guard.ErrorCode = QCD_INVALID_GATE_TYPE;
			return;
		}
	}
	if (hasDuplication(Target_qubits, Target_list_len)) {
		guard.ErrorCode = QCD_DUPLICATED_QUBITS;
		return;
	}


	std::vector<UINT> targets(Target_list_len), paulis(Target_list_len);
	for (qcd_uint i = 0; i < Target_list_len; ++i) {
		targets[i] = Target_qubits[i];
		paulis[i] = Pauli_ids[i] - QCD_Pauli_I;
	}

	ClsPauliGate* pauli_gate = nullptr;
	try {
		auto& circ = context->Editing.second;
		pauli_gate = gate::Pauli(targets, paulis);
		circ->add_gate(pauli_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (pauli_gate) delete pauli_gate;
	}
	catch (InvalidPauliIdentifierException) {
		guard.ErrorCode = QCD_INVALID_GATE_TYPE;
		if (pauli_gate) delete pauli_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdPauliRotationGate(
	const qcd_enum* Pauli_ids,
	double Angle,
	const qcd_uint* Target_qubits,
	qcd_uint Target_list_len
)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}
	if (Pauli_ids == nullptr || Target_qubits == nullptr) {
		guard.ErrorCode = QCD_NULL_POINTER;
		return;
	}
	for (qcd_uint i = 0; i < Target_list_len; ++i) {
		if (Pauli_ids[i] != QCD_Pauli_I &&
			Pauli_ids[i] != QCD_Pauli_X &&
			Pauli_ids[i] != QCD_Pauli_Y &&
			Pauli_ids[i] != QCD_Pauli_Z
			) {
			guard.ErrorCode = QCD_INVALID_GATE_TYPE;
			return;
		}
	}
	if (hasDuplication(Target_qubits, Target_list_len)) {
		guard.ErrorCode = QCD_DUPLICATED_QUBITS;
		return;
	}


	std::vector<UINT> targets(Target_list_len), paulis(Target_list_len);
	for (qcd_uint i = 0; i < Target_list_len; ++i) {
		targets[i] = Target_qubits[i];
		paulis[i] = Pauli_ids[i] - QCD_Pauli_I;
	}

	ClsPauliRotationGate* pauli_gate = nullptr;
	try {
		auto& circ = context->Editing.second;
		pauli_gate = gate::PauliRotation(targets, paulis, Angle);
		circ->add_gate(pauli_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (pauli_gate) delete pauli_gate;
	}
	catch (InvalidPauliIdentifierException) {
		guard.ErrorCode = QCD_INVALID_GATE_TYPE;
		if (pauli_gate) delete pauli_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdRandomUnitaryGate(
	const qcd_uint* Target_qubits,
	qcd_uint Target_list_len
)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}
	if (Target_qubits == nullptr) {
		guard.ErrorCode = QCD_NULL_POINTER;
		return;
	}
	if (hasDuplication(Target_qubits, Target_list_len)) {
		guard.ErrorCode = QCD_DUPLICATED_QUBITS;
		return;
	}


	std::vector<UINT> targets(Target_list_len);
	for (qcd_uint i = 0; i < Target_list_len; ++i) {
		targets[i] = Target_qubits[i];
	}

	QuantumGateMatrix* randu_gate = nullptr;
	try {
		auto& circ = context->Editing.second;
		randu_gate = gate::RandomUnitary(targets);
		circ->add_gate(randu_gate);
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (randu_gate) delete randu_gate;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdNoise(qcd_enum Noise_type, qcd_uint Target_qubit, double Probability)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}
	if (Probability < 0.0 || Probability > 1.0) {
		guard.ErrorCode = QCD_INVALID_PARAMETER;
		return;
	}

	QuantumGateBase* new_noise = nullptr;
	try {
		switch (Noise_type) {
		case QCD_BIT_FLIP:
			new_noise = gate::BitFlipNoise(Target_qubit, Probability);
			break;
		case QCD_DEPHASING:
			new_noise = gate::DephasingNoise(Target_qubit, Probability);
			break;
		case QCD_DEPOLARIZING:
			new_noise = gate::DepolarizingNoise(Target_qubit, Probability);
			break;
		case QCD_INDEPENDENT_XZ:
			new_noise = gate::IndependentXZNoise(Target_qubit, Probability);
			break;
		case QCD_AMPLITUDE_DAMPING:
			new_noise = gate::AmplitudeDampingNoise(Target_qubit, Probability);
			break;
		default:
			guard.ErrorCode = QCD_INVALID_NOISE_TYPE;
			return;
		}
		auto& circ = context->Editing.second;
		circ->add_gate(new_noise);
		context->EditFlag |= HAS_CLASSICAL_BRANCH;
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (new_noise) delete new_noise;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdMeasurement(qcd_uint Target_qubit, qcd_uint Classical_reg_addr)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}

	QuantumGate_Instrument* measure = nullptr;
	try {
		measure = gate::Measurement(Target_qubit, Classical_reg_addr);
		auto& circ = context->Editing.second;
		circ->add_gate(measure);
		context->EditFlag |= HAS_CLASSICAL_BRANCH;
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (measure) delete measure;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdMultiQubitPauliMeasurement(
	const qcd_enum* Pauli_ids,
	const qcd_uint* Target_qubits,
	qcd_uint Target_list_len,
	qcd_uint Classical_reg_addr
)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->Editing.second == nullptr) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}
	if (Pauli_ids == nullptr || Target_qubits == nullptr) {
		guard.ErrorCode = QCD_NULL_POINTER;
		return;
	}
	for (qcd_uint i = 0; i < Target_list_len; ++i) {
		if (Pauli_ids[i] != QCD_Pauli_I &&
			Pauli_ids[i] != QCD_Pauli_X &&
			Pauli_ids[i] != QCD_Pauli_Y &&
			Pauli_ids[i] != QCD_Pauli_Z
			) {
			guard.ErrorCode = QCD_INVALID_GATE_TYPE;
			return;
		}
	}
	if (hasDuplication(Target_qubits, Target_list_len)) {
		guard.ErrorCode = QCD_DUPLICATED_QUBITS;
		return;
	}


	std::vector<UINT> targets(Target_list_len), paulis(Target_list_len);
	for (qcd_uint i = 0; i < Target_list_len; ++i) {
		targets[i] = Target_qubits[i];
		paulis[i] = Pauli_ids[i] - QCD_Pauli_I;
	}

	QuantumGate_Instrument* measure = nullptr;
	try {
		measure = gate::MultiQubitPauliMeasurement(targets, paulis,
			Classical_reg_addr, std::random_device{}());
		auto& circ = context->Editing.second;
		circ->add_gate(measure);
		context->EditFlag |= HAS_CLASSICAL_BRANCH;
	}
	catch (InvalidQubitCountException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		if (measure) delete measure;
	}
	catch (InvalidPauliIdentifierException) {
		guard.ErrorCode = QCD_INVALID_GATE_TYPE;
		if (measure) delete measure;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
	}
}


void qcdCreateObservable(qcd_uint* Observable_handle, const char* OpenFermion_text)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		*Observable_handle = 0;
		return;
	}
	if (context->CircuitWidth == 0) {
		guard.ErrorCode = QCD_NOT_IMPLEMENTED;
		*Observable_handle = 0;
		return;
	}

	std::unique_ptr<Observable> observ{};
	try {
		observ.reset(observable::create_observable_from_openfermion_text(
			OpenFermion_text, context->CircuitWidth));
	}
	catch (QubitIndexOutOfRangeException) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		*Observable_handle = 0;
		return;
	}
	catch (NonHermitianException) {
		guard.ErrorCode = QCD_NON_HERMITIAN;
		*Observable_handle = 0;
		return;
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
		return;
	}
	catch (...) {
		guard.ErrorCode = QCD_WRONG_FORMAT;
		*Observable_handle = 0;
		return;
	}

	if (observ) {
		qcd_uint new_id = guard.newResourceID();
		context->Observables.insert_or_assign(
			new_id,
			std::move(observ)
		);
		*Observable_handle = new_id;
		return;
	}
	else {
		guard.ErrorCode = QCD_EXECUTION_FAILURE;
		*Observable_handle = 0;
		return;
	}
}


void qcdDeleteObservable(qcd_uint Observable_handle)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}

	if (context->Observables.erase(Observable_handle) == 0) {
		guard.ErrorCode = QCD_OBSERVABLE_NOT_EXIST;
		return;
	}
}


void qcdZeroStateInit()
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->CircuitWidth == 0) {
		guard.ErrorCode = QCD_NOT_IMPLEMENTED;
		return;
	}

	if (context->KetBuffer && context->KetBuffer->qubit_count == context->CircuitWidth) {
		context->KetBuffer->set_zero_state();
	}

	try {
		context->KetBuffer = std::make_unique<QuantumState>(context->CircuitWidth);
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
		return;
	}
	catch (...) {
		guard.ErrorCode = QCD_EXECUTION_FAILURE;
		return;
	}
	context->KetBuffer->set_zero_state();
}


void qcdHaarRandomInit()
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->CircuitWidth == 0) {
		guard.ErrorCode = QCD_NOT_IMPLEMENTED;
		return;
	}

	if (context->KetBuffer && context->KetBuffer->qubit_count == context->CircuitWidth) {
		context->KetBuffer->set_Haar_random_state();
	}

	try {
		context->KetBuffer = std::make_unique<QuantumState>(context->CircuitWidth);
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
		return;
	}
	catch (...) {
		guard.ErrorCode = QCD_EXECUTION_FAILURE;
		return;
	}
	context->KetBuffer->set_Haar_random_state();
}


void qcdBitsetInit(qcd_ullong Bitset)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->CircuitWidth == 0) {
		guard.ErrorCode = QCD_NOT_IMPLEMENTED;
		return;
	}
	Bitset &= (1ULL << context->CircuitWidth) - 1;

	if (context->KetBuffer && context->KetBuffer->qubit_count == context->CircuitWidth) {
		context->KetBuffer->set_computational_basis(Bitset);
	}

	try {
		context->KetBuffer = std::make_unique<QuantumState>(context->CircuitWidth);
	}
	catch (std::bad_alloc) {
		guard.ErrorCode = QCD_OUT_OF_MEMORY;
		return;
	}
	catch (...) {
		guard.ErrorCode = QCD_EXECUTION_FAILURE;
		return;
	}
	context->KetBuffer->set_computational_basis(Bitset);
}


void qcdExecuteSegment(qcd_uint Segment_handle)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return;
	}
	if (context->CircuitWidth == 0 || context->Segments.empty()) {
		guard.ErrorCode = QCD_NOT_IMPLEMENTED;
		return;
	}
	if (!context->KetBuffer) {
		guard.ErrorCode = QCD_NOT_INITIALIZED;
		return;
	}
	auto iter = context->Segments.find(Segment_handle);
	if (iter == context->Segments.end()) {
		guard.ErrorCode = QCD_SEGMENT_NOT_EXIST;
		return;
	}

	try {
		iter->second->update_quantum_state(context->KetBuffer.get());
	}
	catch (...) {
		guard.ErrorCode = QCD_EXECUTION_FAILURE;
		return;
	}
}


qcd_ullong qcdGetStateDim()
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return 0;
	}
	if (!context->KetBuffer) {
		guard.ErrorCode = QCD_RESULT_UNAVAILABLE;
		return 0;
	}

	return (qcd_ullong)context->KetBuffer->dim;
}


double qcdGetQubitProbabilityZero(qcd_uint Qubit_index)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return 0.0;
	}
	if (!context->KetBuffer) {
		guard.ErrorCode = QCD_RESULT_UNAVAILABLE;
		return 0.0;
	}
	if (Qubit_index >= context->KetBuffer->qubit_count) {
		guard.ErrorCode = QCD_INVALID_QUBIT;
		return 0.0;
	}

	return context->KetBuffer->get_zero_probability(Qubit_index);
}


double qcdGetBaseProbability(qcd_ullong Base_vector_index)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return 0.0;
	}
	if (!context->KetBuffer) {
		guard.ErrorCode = QCD_RESULT_UNAVAILABLE;
		return 0.0;
	}
	if (Base_vector_index >= (qcd_ullong)context->KetBuffer->dim) {
		guard.ErrorCode = QCD_INVALID_BASE_INDEX;
		return 0.0;
	}

	return std::norm(context->KetBuffer->data_cpp()[Base_vector_index]);
}


qcd_complex qcdGetBaseComponent(qcd_ullong Base_vector_index)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return {};
	}
	if (!context->KetBuffer) {
		guard.ErrorCode = QCD_RESULT_UNAVAILABLE;
		return {};
	}
	if (Base_vector_index >= (qcd_ullong)context->KetBuffer->dim) {
		guard.ErrorCode = QCD_INVALID_BASE_INDEX;
		return {};
	}

	CPPCTYPE result = context->KetBuffer->data_cpp()[Base_vector_index];
	return qcd_complex{ result.real(), result.imag() };
}

double qcdGetStateEntropy()
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return 0.0;
	}
	if (!context->KetBuffer) {
		guard.ErrorCode = QCD_RESULT_UNAVAILABLE;
		return 0.0;
	}

	return context->KetBuffer->get_entropy() / log(2.0);
}

double qcdGetMarginalProbability(
	const qcd_uint* Measure_qubits,
	const qcd_bool* Measure_values,
	qcd_uint Measure_list_len
)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return 0.0;
	}
	if (!context->KetBuffer) {
		guard.ErrorCode = QCD_RESULT_UNAVAILABLE;
		return 0.0;
	}
	if (Measure_qubits == nullptr || Measure_values == nullptr) {
		guard.ErrorCode = QCD_NULL_POINTER;
		return 0.0;
	}
	if (hasDuplication(Measure_qubits, Measure_list_len)) {
		guard.ErrorCode = QCD_DUPLICATED_QUBITS;
		return 0.0;
	}

	const qcd_uint width = context->CircuitWidth;
	std::vector<UINT> measured_vals(size_t(width), UINT(2));
	for (qcd_uint i = 0; i < Measure_list_len; ++i) {
		if (Measure_qubits[i] >= width) {
			guard.ErrorCode = QCD_INVALID_QUBIT;
			return 0.0;
		}
		if (Measure_values[i] != QCD_TRUE && Measure_values[i] != QCD_FALSE) {
			guard.ErrorCode = QCD_INVALID_PARAMETER;
			return 0.0;
		}
		measured_vals[Measure_qubits[i]] = Measure_values[i];
	}
	return context->KetBuffer->get_marginal_probability(measured_vals);
}


qcd_uint qcdGetClassicalValue(qcd_uint Classical_reg_addr)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return 0;
	}
	if (!context->KetBuffer) {
		guard.ErrorCode = QCD_RESULT_UNAVAILABLE;
		return 0;
	}

	return context->KetBuffer->get_classical_value(Classical_reg_addr);
}


double qcdGetExpectation(qcd_uint Observable_handle)
{
	ThreadContextGuard& guard = ThreadContextGuard::getInstance();
	auto context = guard.getContext();

	if (!context) {
		guard.ErrorCode = QCD_INVALID_CONTEXT;
		return 0.0;
	}
	if (context->CircuitWidth == 0 || context->Segments.empty()) {
		guard.ErrorCode = QCD_NOT_IMPLEMENTED;
		return 0.0;
	}
	if (!context->KetBuffer) {
		guard.ErrorCode = QCD_NOT_INITIALIZED;
		return 0.0;
	}
	auto iter = context->Observables.find(Observable_handle);
	if (iter == context->Observables.end()) {
		guard.ErrorCode = QCD_OBSERVABLE_NOT_EXIST;
		return 0.0;
	}

	try {
		auto expect = iter->second->get_expectation_value(context->KetBuffer.get());
		return expect.real();
	}
	catch (...) {
		guard.ErrorCode = QCD_EXECUTION_FAILURE;
		return 0.0;
	}
}


const char* MSG_BLANK = "";
const char* MSG_NO_ERROR = "No Error\n";

const char* MSG_INVALID_CONTEXT =
"[!] Invalid Context\n"
" * the context of this thread is damaged.\n";

const char* MSG_INVALID_QUBIT =
"[!] Invalid Qubit\n"
" * usually qubit index out of range.\n";

const char* MSG_SEGMENT_NOT_EXIST =
"[!] Segment Not Exist\n"
" * 1.the segment to execute is not submitted or deleted or seg_handle is wrong.\n"
" * 2.no segment is being edited.\n";

const char* MSG_INVALID_GATE_TYPE =
"[!] Invalide Gate Type\n"
" * the gate type is not supported in current interface.\n";

const char* MSG_NOT_INITIALIZED =
"[!] (Quantum State) Not Initialized\n"
" * call qcdxxxInit first.\n";

const char* MSG_NOT_IMPLEMENTED =
"[!] (Circuit) Not Implemented\n"
" * call qcdNewCircuit first.\n";

const char* MSG_INVALID_PARAMETER =
"[!] Invalid Parameter\n"
" * things like Circ_width, Control_value, Probability is not reasonable.\n";

const char* MSG_NULL_POINTER =
"[!] Null Pointer\n"
" * you have passed in a nullptr somewhere, check control_qubits and control_values.\n";

const char* MSG_EXECUTION_FAILURE =
"[!] Execution Failure\n"
" * unknown faults that spoil the execution.\n";
const char* MSG_RESULT_UNAVAILABLE =
"[!] Result Unavailable\n"
" * 1.the quantum state buffer has been deleted.\n"
" * 2.call qcdxxxInit first.\n";

const char* MSG_INVALID_BASE_INDEX =
"[!] Invalid Base Index\n"
" * the computational basis index out of range.\n";

const char* MSG_OUT_OF_MEMORY =
"[!] Out Of Memory\n"
" * call qcdQubitCapacity to see how many qubits this computer can handle.\n";

const char* MSG_INVALID_NOISE_TYPE =
"[!] Invalid Noise Type\n"
" * the noise type is not supported in current interface.\n";

const char* MSG_CONTROL_TARGET_COINCIDE =
"[!] Control Target Coincide\n"
" * a qubit controls itself.\n";

const char* MSG_DUPLICATED_QUBITS =
"[!] Duplicated Qubits\n"
" * 1.SWAP gate can only act on two different qubits.\n"
" * 2.the same qubit shows up several times in qubit list.\n";

const char* MSG_OBSERVABLE_NOT_EXIST =
"[!] Observable Not Exist\n"
" * the observable is not exist or observable handle is wrong.\n";

const char* MSG_WRONG_FORMAT =
"[!] Wrong Format\n"
" * the openfermion text has errors in it.\n";

const char* MSG_NON_HERMITIAN =
"[!] Non Hermitian\n"
" * non-Hermitian operator cannot be observable.\n";


qcd_enum qcdGetError() {
	return ThreadContextGuard::getInstance().ErrorCode;
}

const char* qcdWhatError(qcd_enum Error_code)
{
	switch (Error_code) {
	case QCD_NO_ERROR:
		return MSG_NO_ERROR;
		break;
	case QCD_INVALID_CONTEXT:
		return MSG_INVALID_CONTEXT;
		break;
	case QCD_INVALID_QUBIT:
		return MSG_INVALID_QUBIT;
		break;
	case QCD_SEGMENT_NOT_EXIST:
		return MSG_SEGMENT_NOT_EXIST;
		break;
	case QCD_INVALID_GATE_TYPE:
		return MSG_INVALID_GATE_TYPE;
		break;
	case QCD_NOT_INITIALIZED:
		return MSG_NOT_INITIALIZED;
		break;
	case QCD_NOT_IMPLEMENTED:
		return MSG_NOT_IMPLEMENTED;
		break;
	case QCD_INVALID_PARAMETER:
		return MSG_INVALID_PARAMETER;
		break;
	case QCD_NULL_POINTER:
		return MSG_NULL_POINTER;
		break;
	case QCD_EXECUTION_FAILURE:
		return MSG_EXECUTION_FAILURE;
		break;
	case QCD_RESULT_UNAVAILABLE:
		return MSG_RESULT_UNAVAILABLE;
		break;
	case QCD_INVALID_BASE_INDEX:
		return MSG_INVALID_BASE_INDEX;
		break;
	case QCD_OUT_OF_MEMORY:
		return MSG_OUT_OF_MEMORY;
		break;
	case QCD_INVALID_NOISE_TYPE:
		return MSG_INVALID_NOISE_TYPE;
		break;
	case QCD_CONTROL_TARGET_COINCIDE:
		return MSG_CONTROL_TARGET_COINCIDE;
		break;
	case QCD_DUPLICATED_QUBITS:
		return MSG_DUPLICATED_QUBITS;
		break;
	case QCD_OBSERVABLE_NOT_EXIST:
		return MSG_OBSERVABLE_NOT_EXIST;
		break;
	case QCD_WRONG_FORMAT:
		return MSG_WRONG_FORMAT;
		break;
	case QCD_NON_HERMITIAN:
		return MSG_NON_HERMITIAN;
		break;
	default:
		return MSG_BLANK;
		break;
	}
}

void qcdClearError() {
	ThreadContextGuard::getInstance().ErrorCode = QCD_NO_ERROR;
}