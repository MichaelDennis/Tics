/*

MIT License

Copyright (c) 2026 Michael Dennis McDonnell

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files(the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions :

copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

//-----------------------------------------------------------------------------
// Copyright (c) 2026, Tics Realtime (Michael Dennis McDonnell)
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Start guard
//-----------------------------------------------------------------------------
#ifndef TicsHppGuard
#define TicsHppGuard

//-----------------------------------------------------------------------------
// Includes
//-----------------------------------------------------------------------------
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

//-----------------------------------------------------------------------------
/// Start TicsNameSpace.
///
/// Enclose almost the entire header file in the TicsNameSpace.
//-----------------------------------------------------------------------------
namespace TicsNameSpace
{

// The stack element type.
typedef unsigned int StackType;

// The timer counter element type.
typedef unsigned int TimerTickType;

// A pointer to a function type.
typedef void (*UserResetType)();

//-----------------------------------------------------------------------------
/// ASM Externals
//-----------------------------------------------------------------------------
extern "C" void TaskSwitch(void **currentTaskSavedSp, void *newTaskSavedSp);

//-----------------------------------------------------------------------------
/// C Externals
//-----------------------------------------------------------------------------
extern "C" TimerTickType GetSystemTickCount();

//-----------------------------------------------------------------------------
// Forward class declarations
//-----------------------------------------------------------------------------
class TaskClass;
class FifoClass;
class MemNodeClass;
class MemMgrClass;
class ContextSwitchX86GppClass;
class TicsSystemTaskClass;
class DummyTaskClass;
class StartupTaskClass;

//-----------------------------------------------------------------------------
// Function prototypes
//-----------------------------------------------------------------------------
bool SafeModeIsOff();
void UpdateCurrentTask(TaskClass *nextTask);

//-----------------------------------------------------------------------------
/// C++ Externals
//-----------------------------------------------------------------------------
extern TicsSystemTaskClass TicsSystemTask;

//-----------------------------------------------------------------------------
// Defines
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Macros
//-----------------------------------------------------------------------------
#define InRange(minValue, maxValue, value) ((value) <= (maxValue) && (value) >= (minValue))
#define AlignDownMask(type) (~(sizeof(type) - 1))

//-----------------------------------------------------------------------------
// General enums
//-----------------------------------------------------------------------------

enum TicsNamespaceEnum
{
    //---------------------------------------------------------------------------
    // General enums
    //---------------------------------------------------------------------------

    // The maximum number of characters allowed in a string, including a
    // terminating 0.
    MaxNumStringChars = 32,

    // The maximum number of characters allowed in a MemSet function call.
    MaxNumMemSetChars = 0xffff,

    // The maximum allowed size of a timer.
    MaxTimerSize = (0x80000000 - 1),

    // The number of system clock ticks per millisecond.
    NumSystemClocksPerMs = 1,

    // The number of bytes in the Tics dynamic memory space.
    SizeMemMgr = (0x8000 * 2),

    // The default number of interface fifo slots.
    NumInterfaceFifoSlots = 16,

    // The default size for an interface fifo slot.
    InterfaceFifoSlotSize = 8,

    // The maximum number of msgs allowed in the array
    // passed to the array version of TaskClass::Wait(int *msgs);
    MaxAllowedMsgsInRecv = 8,

    // Array end marker. A general marker used to mark the end
    // of an array.
    ArrayEndMarker = 99999,

    // A mask used to align an address on a 16 byte boundary for ABI conformance.
    SixteenByteBoundaryMask = ~0xf,

    //---------------------------------------------------------------------------
    // Tics system flags. Thee flags apply to all tasks.
    //---------------------------------------------------------------------------

    // When set, this flag performs extra checking.
    SafeModeFlag = 1,

    // When set, the WatchDogTimer flag is checked at each context switch. Unused.
    WatchDogFlag = 2,

    // If set, this flag blocks dynamic memory allocation.
    DynamicMemoryAllocationNotAllowedFlag = 4,
};

//-----------------------------------------------------------------------------
// Linked list node priorities.
//-----------------------------------------------------------------------------

enum NodePriorityEnum
{
    // Forces the Tail to be the last node in the list.
    TailPriority = 0,

    // Forces the Head to be the first node in the list.
    HeadPriority = 10000,

    // The DummyTask should run first, so make it the hightest system level priority.
    DummyTaskPriority = HeadPriority - 1,

    // The StartupTask should run second, so give it a priority 1 less than the DummyTask.
    StartupTaskPriority = DummyTaskPriority - 1,

    // Most other system tasks run at this priority.
    SystemTaskPriority = StartupTaskPriority - 1,

    // Force the IdleTask to always be the last msg node in the ReadyList.
    IdleTaskPriority = 1,

    // The 3 user priorities.
    LowPriority = 1000,
    MediumPriority = 3000,
    HighPriority = 4000,
};

//-----------------------------------------------------------------------------
// --Msg numbers--
//
// --Overview--
//
// Msg numbers are numbers that identify the purpose of a msg so that the
// receiver of the msg can determine what action to take. The MsgNum is a
// data member of the MsgClass.
//
// --Msg number range and enum assignment--
//
// Msg numbers span the entire int number range, however, currently the
// valid msg number range is from 0 to 50,000. Tics reserves the right
// to provide enum definitions for msg numbers 0 - 1999, and the user is free
// to assign enum definitions to the rest of the range.
//
// -- Msg number usage--
//
// The user is free to use (but not define) all msg numbers defined by Tics. For
// example, the user might find it useful to use the Tics defined StartMsg and
// StopMsg. And of course the user can use all of his own enum defined msgs.
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Tics defined msg numbers.
//-----------------------------------------------------------------------------
enum MsgNumEnum
{
    // This must be the first and smallest defined msg number.
    FirstMsg = 0,

    NullMsg,
    AnyMsg,
    RunMsg,
    GoMsg,
    StartMsg,
    StopMsg,
    DoneMsg,
    ScheduleMsg,
    HelloMsg,
    RqstMsg,
    GrantMsg,
    TimeoutMsg,
    WakeupMsg,
    AskMsg,
    ReplyMsg,
    OkayMsg,
    DeleteTaskMsg,
    NotifyMsg,
    OnMsg,
    OffMsg,
    IsrMsg,
    ResetMsg,
    StatusMsg,
    SuccessMsg,
    FailMsg,
    InvalidMsg,
    DataAvailable,
    InterfaceMsg,
};

//-----------------------------------------------------------------------------
// Valid msg number range
//-----------------------------------------------------------------------------
enum ValidMsgNumEnum
{
    // Minimum allowed msg number for all msgs, including system msgs.
    MinMsgNum = 0,

    // Maximum allowed msg number for all msgs, including system msgs.
    MaxMsgNum = 50000
};

//-----------------------------------------------------------------------------
// Valid priority range
//-----------------------------------------------------------------------------
enum
{
    // Minimum allowed msg number.
    MinPriority = IdleTaskPriority,

    // Maximum allowed msg number.
    MaxPriority = DummyTaskPriority
};

//-----------------------------------------------------------------------------
// Error numbers
//------------------- ----------------------------------------------------------
// The explanation should be clear from the error name.
// Don't confuse these with the inter-task communication msgs defined
// above. These are just numbers that are passed to
// ErrorHandlerClass::Report(int errorNum).
enum ErrorMsgEnum
{
    ErrorArgNotDefined = 1001,
    ErrorSenderOrReceiverNotDefined = 1002,
    ErrorMsgIsAlreadyInAList = 1003,
    ErrorDestinationMsgIsNotInAList = 1004,
    ErrorBothArgsPointToTheSameMsg = 1005,
    ErrorMsgCannotHaveHeadOrTailPriority = 1006,
    ErrorDestinationMsgCannotBeTheTail = 1007,
    ErrorListIdIsInvalid = 1008,
    ErrorCannotUnlinkFromAnEmptyList = 1009,
    ErrorCannotUnlinkAnInvalidMsg = 1010,
    ErrorMsgIsNotTheOriginalMsg = 1011,
    ErrorMsgToUnlinkIsNotInTheList = 1012,
    ErrorMsgToUnlinkIsNotInTheList2 = 1013,
    ErrorMsgToUnlinkIsInTheWrongList = 1014,
    ErrorUnlinkListIdFailure = 1015,
    ErrorAttemptToUnlinkHeadOrTail = 1016,
    ErrorChecksumFailure = 1017,
    ErrorCannotAddAMsgToAFullList = 1018,
    ErrorCannotAddANullMsg = 1019,
    ErrorCannotAddAMsgThatIsAlreadyInAnotherList = 1020,
    ErrorCannotRemoveANullMsg = 1021,
    ErrorCannotRemoveANodeFromAnEmptyList = 1022,
    ErrorCannotRemoveTheHeadOrTailMsg = 1023,
    ErrorCannotRemoveAMsgIfItIsNotInAList = 1024,
    ErrorCouldNotAllocateMemory = 1025,
    ErrorByteAllocationRequestMustBeInMultiplesOfWords = 1026,
    ErrorDeAllocationSignatureMismatch = 1027,
    ErrorAttemptToDeallocateToTheWrongPool = 1028,
    ErrorDefaultStackSizeOutOfRange = 1029,
    ErrorCurrentSpIsBelowStackBottom = 1030,
    ErrorCurrentSpIsAboveStackTop = 1031,
    ErrorStackOverFlow = 1032,
    ErrorStackPadAreaWasWrittenTo = 1033,
    ErrorTheNextTaskToRunPtrIsNull = 1034,
    ErrorTheNextTaskToRunDoesNotExist = 1035,
    ErrorMsgDroppingIsNotAllowedHere1 = 1036,
    ErrorListIsFullCannotInsert = 1037,
    ErrorListHeadOrTailCorruption = 1038,
    ErrorListHeadOrTailLinkageIssue = 1039,
    ErrorListHeadOrTailPriorityIssue = 1040,
    ErrorListIntegrityCheckMsgCorruption = 1041,
    ErrorAttemptToRemoveAMsgFromAnEmptyList = 1042,
    ErrorNullTaskPointerInTaskExists = 1043,
    ErrorNullTaskPointerInSchedule = 1044,
    ErrorTaskDoesNotExistInSchedule = 1045,
    ErrorNullTaskPtrInCheckForInterrupts = 1046,
    ErrorAttemptToDeleteANonExistentTask = 1047,
    ErrorAttemptToDeleteTheCurrentTask = 1048,
    ErrorAttemptToDeleteASystemTask = 1049,
    ErrorAttemptToDeleteACorruptedMsg = 1050,
    ErrorMsgPriorityIsOutOfRange = 1051,
    ErrorInvalidMsgDelay = 1052,
    ErrorReceiverTaskPtrIsNull = 1053,
    ErrorSenderTaskPtrIsNull = 1054,
    ErrorReceiverTaskPtrIsNullInSend = 1055,
    ErrorReceiverTaskDoesNotExistInSendSafetyChecks = 1056,
    ErrorTaskDoesNotExist = 1057,
    ErrorMustHaveAtLeastTwoFifoSlots = 1058,
    ErrorCannotAllocateFifoMemory = 1059,
    ErrorAttemptToAddToAFullFifo = 1060,
    ErrorTaskIdMismatch = 1061,
    ErrorTaskIdMismatchCorruptedMsg = 1062,
    ErrorNullTaskPointer = 1063,
    ErrorMaxAllowedMsgsInRecv = 1064,
    ErrorAttemptToDeleteANullNode = 1065,
    ErrorAttemptToDeleteANonExistentNode = 1066,
    ErrorNullMsgPtrInCancel = 1067,
    ErrorBadTimerTickCount = 1068,
    ErrorAttemptToDestroyAnUnlinkedNode = 1069,
    ErrorMaxNumberOfListNodesExceeded = 1070,
    ErrorAttemptToScheduleANonexistentTask = 1071,
    ErrorIsrDidNotAddDataToFifo = 1072,
    ErrorNullPointerInMemCopy = 1073,
    ErrorInvalidNumCharsInMemCopy = 1074,
    ErrorOverlapInMemCopy = 1075,
    ErrorNullPointerInMemSet = 1076,
    ErrorAttemptToRemoveFromAnEmptyFifo = 1077,
    ErrorInvalidStackSize = 1078,
    ErrorInvalidPriority = 1079,
    ErrorUnsupportedCpuType = 1080,
    ErrorMsgDroppingIsNotAllowedHere2 = 1081,
    ErrorReceiverTaskDoesNotExist = 1082,
    ErrorCouldNotCancelMsg = 1083,
    ErrorNullPointerInMemCompare = 1084,
    ErrorMaxNumCharsIsZeroInMemCompare = 1085,
    ErrorNoMatchForTaskName = 1086,
    ErrorAttemptToReturnFromATask = 1087,
    ErrorAttemptToReturnFromMain = 1088,
    ErrorDynamicMemoryAllocationIsBlocked = 1089,
    ErrorNumNodesInListIsInvalid = 1090,
    ErrorInvalidNumCharsInMemSet = 1091,
    ErrorOverlapErrorInMemCopy = 1092,
    ErrorUserCannotProvideFifoSpace = 1093,
    ErrorNullPointerInTaskClassReply = 1094,
    ErrorReceiverIsNullInMsgClassInit = 1095,
    ErrorNullReceiverPointer = 1096,
    ErrorMsgDelayIsOutOfRange = 1097,
    ErrorListNodeCountMismatch = 1098,
    ErrorMsgNumIsOutOfRange = 1099,
    ErrorInvalidFifoSlotSize = 1100,
    ErrorMemoryNotInWords = 1101,
    ErrorAttemptToDeleteAnUndeletableTask = 1102,
    ErrorReceivedMsgHasBeenRecycled = 1103,
};

//-----------------------------------------------------------------------------
// Tics Class Definitions
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// TicsBaseClass
//
// Base class. All Tics classes are derived from this class.
//-----------------------------------------------------------------------------
class TicsBaseClass
{
  public:
    // Data

    // Unique id number that is assigned to an instance on creation and deletion.
    static int IdCounter;

    // Whenever we switch to a new task, we increment the session number. Used for error checking.
    static int SessionNum;

    // The actual id. See the constructor and destructor.
    int Id = 0;

    // Functions

    // Constructor.
    TicsBaseClass();

    // Destructor.
    virtual ~TicsBaseClass(void);

    // Overrides operator new for all subclasses.
    static void *operator new(size_t size);

    // Overrides operator delete for all subclasses.
    static void operator delete(void *p);
};

//-----------------------------------------------------------------------------
// NodeClass
//
// The base class from which all list node classes are derived.
//-----------------------------------------------------------------------------
class NodeClass : public TicsBaseClass
{
  public:
    // Data

    // Pointer to the next node in the list.
    NodeClass *Next;

    // Pointer to the previous node in the list.
    NodeClass *Prev;

    // Optional msg data for usage by users.
    int Data;

    // MDM void * Ptr;

    // A unique number that identifies the list that this node is in.
    // A ListId of 0 means the node is not contained in a list.
    int ListId = 0;

    // A number used to determine where in a list the node is inserted. See
    // ListClass::AddByPriority() for details.
    int Priority;

    // Functions

    // Constructor.
    NodeClass(int data = 0, int priority = MediumPriority)
        : Next(0), Prev(0), Data(data), ListId(0), Priority(priority)
    {
    }

    // Determines if a list is valid.
    bool ListIdIsValid(int listId)
    {
        // Returns true if this node is in the list whose list id is
        // listId or is not in a list, otherwise, false.
        return listId == ListId || ListId == 0;
    }

    // Returns true if this node is in a list.
    bool IsInAList() { return ListId != 0; }

    // Mark this node as being in a list.
    void SetAsInAList(int listId) { ListId = listId; }

    // Mark this node as not being in a list.
    void SetAsNotInAList() { ListId = 0; }
};

//-----------------------------------------------------------------------------
// FlagsClass
//
// Classes instantiate this class to allow the user to set options.
//-----------------------------------------------------------------------------
class FlagsClass : public TicsBaseClass
{
  public:
    // Data

    // Each bit of this integer represents a flag.
    unsigned int FlagBits;

    // Functions

    // FlagsClass constructor. All flags are initialized to 0.
    FlagsClass(unsigned int flags = 0) : FlagBits(flags) {}

    // Set one or more flags with a mask.
    void Set(unsigned int mask) { FlagBits |= mask; }

    // Clear one or more FlagBits with a mask.
    void Clr(unsigned int mask) { FlagBits &= (~mask); }

    // Check if one or more mask bits are set in FlagBits.
    bool IsSet(unsigned int mask) { return FlagBits & mask; }

    // Check if one or more mask bits are clear in FlagBits.
    bool IsClr(unsigned int mask) { return ~FlagBits & mask; }
};

//-----------------------------------------------------------------------------
/// \class MsgClass
///
/// \brief Represents a message sent between tasks in the Tics system.
///
/// A MsgClass encapsulates all information required for inter‑task
/// communication, including routing, timing, priority, and optional data.
/// Messages are allocated from fixed block pools and deleted automatically
/// by the scheduler after the receiving task suspends.
//-----------------------------------------------------------------------------

class MsgClass : public NodeClass
{
  public:
    // Data

    /// The id of the task that will receive this message.
    int ReceiverId;

    /// The message number indicating the action requested of the receiver.
    int MsgNum;

    /// Delay in system ticks before the message is delivered (0 = immediate).
    TimerTickType Delay;

    /// Absolute system tick time when the message should be delivered.
    TimerTickType EndTime;

    /// The task sending the message.
    TaskClass *Sender;

    /// The task receiving the message.
    TaskClass *Receiver;

    /// The SessionNum in which this msg was retrieved in Recv().
    int OriginalSessionNum = 0;

    // Functions

    // Constructor
    MsgClass(TaskClass *receiver, int msgNum = StartMsg, int data = 0, int delay = 0,
             int priority = MediumPriority, TaskClass *sender = 0);

    // Destructor.
    ~MsgClass();

    // Performs dynamic initialization of the message.
    void Init();

    // Validates constructor arguments.
    void CheckParameters();

    // Returns true if the message number matches.
    bool Is(int msgNum) { return msgNum == MsgNum; }
};

//-----------------------------------------------------------------------------
//  List class.
//
// Manages a doubly linked list, ordered by priority.
//-----------------------------------------------------------------------------
class ListClass : public TicsBaseClass
{
  public:
    enum ListClassEnum
    {
        // The default number of nodes allowed in the list.
        DefaultMaxNodes = 32
    };

    // The current number of nodes in the list.
    int NumNodesInList;

    // The maximum number of nodes allowed in the list.
    int MaxNodes;

    // The head of the list. The head does not contain data.
    NodeClass ActualHead;

    // The tail of the list. The tail does not contain data.
    NodeClass ActualTail;

    // A pointer to the head of the list.
    NodeClass *Head;

    // A pointer to the tail of the list.
    NodeClass *Tail;

    // Functions

    // Constructor.
    ListClass(int maxNodes = DefaultMaxNodes);

    // Destructor.
    ~ListClass();

    // Returns true if the arg is the head.
    bool IsHead(NodeClass *a) { return a == Head; }

    // Returns true if the arg is the tail.
    bool IsTail(NodeClass *a) { return a == Tail; }

    // Unlinks the node from the list.
    NodeClass *Unlink(NodeClass *a = 0);

    // Returns true if the list is empty.
    bool IsEmpty(void);

    // Returns true if the list is not empty.
    bool IsNotEmpty(void);

    // Returns true if the list is full. See MaxNodes.
    bool IsFull(void);

    // Inserts node a after node b.
    void Insert(NodeClass *a, NodeClass *b);

    // Adds the node to the list according to its priority.
    void AddByPriority(NodeClass *a);

    // Adds the node to the end of the list.
    void Add(NodeClass *a);

    // Unlinks the node from the list. If no arg list given, then it defaults
    // to 0, which is interpreted as a request for the first node in the list.
    NodeClass *Remove(NodeClass *a = 0);

    // Remove and delete all the items in the list.
    void Flush();

    // Remove and delete all occurrences of a node from the list based on the
    // id.
    bool Delete(int id);

    // Remove and delete all occurrences of a node from the list based on the
    // node pointer.
    bool Delete(NodeClass *node);

    // Run various checks on the list.
    void CheckListIntegrity(void);

    //  Run various checks prior to inserting a node into a list.
    void DoInsertSafetyChecks(NodeClass *a, NodeClass *b);
};

//-----------------------------------------------------------------------------
// MsgList class.
//
// Manages a list of MsgClass items.
//-----------------------------------------------------------------------------
class MsgListClass : public ListClass
{
  public:
    // Remove all references to a particular task from the list.
    bool RemoveTaskReferences(TaskClass *task);
};

//-----------------------------------------------------------------------------
// DeleteList class.
//
// A list of msgs tagged for deletion at the next context switch.
//-----------------------------------------------------------------------------
class DeleteListClass : public ListClass
{
  public:
    // Data
    enum
    {
        // MDM Note: this has not yet ben implemented.
        // Always keep the "n" newest msgs in the list. Used as a flight recorder.
        // When the Flush function is called it deletes all msgs except the
        // newest "n" msgs. So, for example, if MinNumMsgsToKeep = 16, and
        // NumNodesInList = 20, Flush() will delete the 4 msgs at the front of
        // the list only.
        DefaultNumMsgsToKeep = 16
    };

    //
    int NumMsgsToKeep = 0;
};

//-----------------------------------------------------------------------------
// Task List class.
//
// A list of all tasks currently in the system.
//-----------------------------------------------------------------------------
class TaskListClass : public ListClass
{
  public:
    // Functions

    // Remove all references to a particular task from the task list.
    void RemoveTaskReferences(TaskClass *task, bool removeTheTaskItselfAlso = false);

    // Remove the indicated task from the task list.
    void RemoveTask(TaskClass *task);

    // Add the task to the task list.
    void Add(TaskClass *task);

    // Return true if the task exists in the TaskList.
    bool TaskExists(TaskClass *task, int id = 0);

    // Return true if the task with the indicated id exists.
    bool TaskExists(int taskId);

    // Returns a pointer to the task with the indicated name.
    TaskClass *GetTaskPointer(const char *name);
};

//-----------------------------------------------------------------------------
// Delay List class.
//
// A list of all delayed msgs currently in the system.
//-----------------------------------------------------------------------------
class DelayListClass : public MsgListClass
{
  public:
    // Data

    // The system tick count at the time of the last CheckForTimeouts() call.
    TimerTickType LastTime;

    // Functions

    // Adds a msg to the delay list according to its delay time.
    void AddByDelay(MsgClass *a);

    // Check the DelayList for expired msgs and adds them to the ReadyList.
    void CheckForTimeouts();
};

//-----------------------------------------------------------------------------
// Stack class.
//
// This class manages a task's stack.
//-----------------------------------------------------------------------------
class StackClass : public TicsBaseClass
{
  public:
    // Data

    enum StackClassEnum
    {
        // Default stack size.
        DefaultStackSizeInBytes = (1024 * 2),

        // The pad is a warning area at the end of stack memory.
        DefaultStackPadSizeInBytes = 32,

        // The stack must be at least this large.
        MinStackSizeInBytes = (1024 * 1),

        // The stack must not exceed this size.
        MaxStackSizeInBytes = (1024 * 8),

        // This byte pattern is written to the pad area as a visual aid.
        DefaultStackPadBytePattern = 0x22,

        // This word pattern is written to the pad area as a visual aid.
        DefaultStackPadWordPattern = 0x22222222,
    };

    // Data

    // Stack size in bytes.
    int StackSizeInBytes;

    // Stack pad size in bytes.
    int StackPadSizeInBytes;

    // Pointer to the top of the stack.
    StackType *StackTop;

    // Pointer to the bottom of the stack.
    StackType *StackBottom;

    // The saved stack pointer of a task prior to performing a context switch.
    // It is used to restore the task's stack when it is resumed.
    StackType *SavedSp;

    // Functions

    // StackClass constructor.
    StackClass(int stackSizeInBytes = DefaultStackSizeInBytes,
               int stackPadSizeInBytes = DefaultStackPadSizeInBytes);

    // StackClass destructor.
    ~StackClass();

    // Prime the stack to handle restoring context when the task first runs.
    void PrimeStack();

    // Check for valid stack size.
    bool StackSizeIsValid(int stackSizeInBytes);

    // Check the stack for validity.
    void Check();

    // Adjust stack top to a 16 byte boundary to conform to ABI rules. This adjustment may also
    // change the stack size.
    void AdjustStackTopAndStackSize();
};

//-----------------------------------------------------------------------------
// Fifo class.
//
// Manages a circular fifo queue. Used for communications between Tics and
// the outside world of interrupts, multiple CPUs, etc.
//-----------------------------------------------------------------------------
class FifoClass : public TicsBaseClass
{
  public:
    // Data

    enum FifoClassEnum
    {
        // The default number of items in the fifo.
        DefaultNumFifoItems = 16,

        // The maximum number of fifo slots allowed.
        MaxNumFifoSlots = 128,

        // Maximum allowed fifo slot size.
        MaxFifoSlotSizeInBytes = 4096,

    };

    // Pointer to the oldest item in the fifo. Items are removed from the front.
    void *volatile Front;

    // Pointer to the newest item in the fifo. Items are added to the rear.
    void *volatile Rear;

    // This is a pointer to the start of the space where the fifo lives.
    void *FifoSpace;

    // The last valid byte in the fifo. Used to determine when to wrap.
    char *LastFifoByte;

    // The size of a fifo slot.
    int SlotSizeInBytes;

    // The total number of slots in the fifo.
    int NumSlots;

    // The total size of the fifo space in bytes.
    int FifoSizeInBytes;

    // Functions

  private:
    // Increments the current slot pointer.
    void *Bump(void *item);

  public:
    // Constructor.
    FifoClass(int slotSizeInBytes, int numSlots = NumInterfaceFifoSlots);

    // Destructor.
    ~FifoClass();

    // Add an item to the fifo.
    void Add(void *item);

    // Remove the item at the front of the fifo.
    void *Remove(void *item);

    // Returns true if the fifo is empty.
    bool IsEmpty();

    // Returns true if the fifo is not empty.
    bool IsNotEmpty();

    // Returns true if the fifo is full.
    bool IsFull();

    // The current number of items in the fifo.
    int NumItems();

    // Resets the front and rear pointers.
    void Reset();
};

//-----------------------------------------------------------------------------
// TaskClass
//
// The TaskClass is the base class from which all tasks are created.
//-----------------------------------------------------------------------------
class TaskClass : public NodeClass
{
  public:
    // Data

    enum GeneralEnum
    {
        // The default numTicks used in the Pause() member function when no arg is provided.
        DefaultNumTicks = 1000
    };

    //----------------------------------------------------------------
    // These are flag masks and are used to set flags in the Flags
    // member variable of this class (TaskClass). The FlagsClass
    // has member functions to set, clear, and test the flags.
    // See the FlagsClass for details.
    //----------------------------------------------------------------
    enum FlagsEnum
    {
        // If set, unexpected msgs are dropped. For example, if the task is waiting for msg a
        // but receives msg b, msg b is dropped, otherwise, it stays in the task's MsgList.
        DropUnexpectedMsgsFlag = 1,

        // If set, a task will not be scheduled to run, (added to the ReadyList),
        // when it is created.
        DoNotScheduleTaskOnCreationFlag = 2,

        // If set, this task is a system task.
        SystemTaskFlag = 4,

        // If set, Tics will disallow the deletion of the task.
        UndeletableTaskFlag = 8,
    };

    // Optional task name.
    const char *Name;

    // Flag word that contains various flag bits.
    FlagsClass Flags;

    // The task's msg list. Msgs sent to this task are placed into the MsgList
    // according to the msg priority.
    MsgListClass MsgList;

    // See the Schedule() function in Tics.cpp to understand how the task priority is used.
    int Priority;

    // The task's stack. Every task needs its own stack.
    StackClass Stack;

    // Functions

    // Constructor
    TaskClass(const char *Name = 0, int Priority = MediumPriority, unsigned int Flags = 0,
              int StackSizeInBytes = StackClass::DefaultStackSizeInBytes);

    // TaskClass destructor
    ~TaskClass();

    // Returns true if this is a system task.
    bool IsASystemTask() { return Flags.IsSet(SystemTaskFlag); }

    // Returns true if this is a system task.
    bool IsAnUndeletableTask() { return Flags.IsSet(UndeletableTaskFlag); }

    // Check for stack overflow or underflow.
    void CheckStack() { Stack.Check(); }

    // Checks stack size.
    bool StackSizeIsValid(int stackSizeInBytes);

    // Checks that user priority is in the allowed range.
    bool UserPriorityIsValid(int priority);

    // The actual body of the user's task. It must be implemented by the user.
    virtual void Task() = 0;

    // Returns true if the task exists based on a pointer to the task.
    bool TaskExists(TaskClass *task = 0);

    // Returns true if the task exists based on the task id.
    bool TaskExists(int id);

    // Deletes a sent msg.
    bool Cancel(MsgClass *msg, int nodeId = 0);

    // Adds the task to the Ready List. If the task arg is 0, then "this" task is used.
    void Schedule(TaskClass *task = 0);

    // Send a pre-made msg.
    MsgClass *Send(MsgClass *msg);

    // Dynamically creates a msg from the args and sends it to the indicated task.
    MsgClass *Send(TaskClass *task, int msgNum = NullMsg, int data = 0, int delay = 0,
                   int priority = MediumPriority, TaskClass *sender = 0);

    // Reply to a received msg.
    void Reply(MsgClass *receivedMsg, int msgNum = NullMsg, int data = 0, int delay = 0,
               int priority = MediumPriority, TaskClass *sender = 0);

    // Suspends the current task by the indicated number of system clock ticks.
    MsgClass *Pause(int numTicks = DefaultNumTicks, int priority = MediumPriority);

    // Creates and sends a delayed msg for the current task.
    MsgClass *StartTimer(int numTicks = DefaultNumTicks, int priority = MediumPriority,
                         int msgNum = TimeoutMsg);

    // The current task sends a msg to itself, then waits for it. This allows other
    // tasks to run. Seldom used. Tasks usually wait for a msg.
    void Yield(void);

    // Suspends the current task until the indicated msg is received.
    MsgClass *Wait(int msgNum = AnyMsg);

    // Suspends the current task until the any msg in the array received.
    MsgClass *Wait(int *msgNumArray, int numMsgs);

    // Wait for an item to be added to a fifo.
    void Wait(FifoClass *fifo, void *data);

    // Returns a pointer to the indicated msg if it is in the task's MsgList,
    // otherwise it suspends.
    MsgClass *Recv(int msgNum = AnyMsg);

    // Returns a pointer to the any of the msgs in the array if it is in the task's MsgList,
    // otherwise it suspends.
    MsgClass *Recv(int *msgNumArray, int numMsgs);

    // Suspends the current task. See the Suspend() function for details.
    void Suspend();

    // Returns true if any of the bits in the mask are true.
    bool GetFlag(int mask)
    {
        // Check the Flags against the mask.
        return Flags.IsSet(mask);
    }

    // Set one or more mask bits in the Flags.
    void SetFlag(int mask)
    {
        // Set the mask bits in the Flags.
        Flags.Set(mask);
    }

    // Clear all the mask bits in the Flags.
    void ClrFlag(int mask)
    {
        // Clear the indicated bits.
        Flags.Clr(mask);
    }
};

//-----------------------------------------------------------------------------
// IdleTaskClass
//
// The IdleTaskClass instance runs when there are no other tasks to run.
// It accomplishes this by running at a lower priority than all other user
// tasks.
//-----------------------------------------------------------------------------
class IdleTaskClass : public TaskClass
{
  public:
    // Functions

    // Constructor.
    IdleTaskClass(const char *name = 0, int priority = IdleTaskPriority,
                  int flags = SystemTaskFlag);

    // Task function.
    void Task();
};

//-----------------------------------------------------------------------------
// StartupTaskClass
//
// The StartupTaskClass instance, (StartupTask), is a task used to
// represent the next task to run at startup. This is necessary
// because when starting the first task after power on, there must be a
// currently running task and a next task to run. The Startup task becomes
// the next task to run when it is pulled from the ReadyList. The StartupTask
// will always be the first task to run because it has a higher priority
// than any other task, which puts it at the top of the ReadyList.
//-----------------------------------------------------------------------------
class StartupTaskClass : public TaskClass
{
  public:
    // Functions

    // Constructor.
    StartupTaskClass(const char *name = 0) : TaskClass(name, StartupTaskPriority, SystemTaskFlag) {}

    // Task function.
    void Task();
};

//-----------------------------------------------------------------------------
// DummyTaskClass
//
// When we switch to the StartupTask on startup, the context switching code
// requires a currently running task whose context must be saved. The
// DummyTask serves this purpose. Note that the DummyTask sets the
// DoNotScheduleTaskOnCreationFlag to 1, which means that the DummyTask is not
// inserted into the ReadyList on startup. This is necessary because if
// we schedule it to run on startup, then when it is pulled out of the ReadyList
// to run, it will need a CurrentTask to perform the task switch to the
// DummyTask, but on powerup, there is no CurrentTask if we try to
// switch to the DummyTask. As mentioned above, that is the whole purpose
// behind the DummyTask - to act as the CurrentTask so that when StartupTask
// is pulled out of the ReadyList, the DummyTask acts as the CurrentTask so
// so that the task switching logic can work properly.
//-----------------------------------------------------------------------------
class DummyTaskClass : public TaskClass
{
  public:
    // Functions

    // Constructor.
    DummyTaskClass(const char *name = 0);

    // Task function.
    void Task();
};

//-----------------------------------------------------------------------------
// ErrorHandlerClass
//
// The ErrorHandlerClass Report() function is called when any error is detected.
//-----------------------------------------------------------------------------
class ErrorHandlerClass : public TicsBaseClass
{
  public:
    // Data

    volatile int SavedErrorNum;

    // Functions

    void Report(int errorNum = 0);
};

//-----------------------------------------------------------------------------
// TicsSystemTaskClass
//
// This task is used by Tics internally.
//-----------------------------------------------------------------------------
class TicsSystemTaskClass : public TaskClass
{
  public:
    // Functions

    // Constructor
    TicsSystemTaskClass(const char *name)
        : TaskClass(name, SystemTaskPriority, (DropUnexpectedMsgsFlag | SystemTaskFlag)) {};

    // The task.
    void Task();
};

//-----------------------------------------------------------------------------
// NodeHeaderClass
//
// A header for memory blocks which are linked list elements of the memory
// pool used by the overridden operators new and delete.
//-----------------------------------------------------------------------------
class NodeHeaderClass : public TicsBaseClass
{
  public:
    // Data

    enum NodeHeaderClassEnum
    {
        // Used to check if a memory block was corrupted.
        SignatureValue = 0x01234567
    };

    // Contains the SignatureValue listed above. Used to detect node corruption.
    int Signature;

    // Number of bytes in the memory block not including the header.
    int NumBytesRequested;

    // The memory mgr pool to which this node belongs.
    MemMgrClass *MemMgrPool;

    // The pointer to the next node in the memory pool's singly linked list.
    MemNodeClass *Next;

    // Functions

    // Initialize the member variables.
    void Initialize(int numBytesRequested, MemMgrClass *memMgrPool);

    // Returns true if the Signature member variable contains the correct signature.
    bool SignatureMatches();

    // Returns true if the arg points to the proper memory pool. Tics allows for
    // more than one memory pool.
    bool MemMgrMatches(MemMgrClass *memMgrPool);
};

//-----------------------------------------------------------------------------
// MemNodeClass
//
// A memory block is made up of two sections, a header portion (NodeHeaderClass)
// and a data portion that contains the actual user data. This class is the
// data portion of the memory block.
//-----------------------------------------------------------------------------
class MemNodeClass : public NodeHeaderClass
{
  public:
    // Data

    // The offset from the MemNode base to the start of the user memory. The overridden C++ new
    // operator returns a pointer to this area of the allocated block.
    unsigned int StartOfUserArea;

    // Functions

    // Constructor
    MemNodeClass(int numBytesRequested, MemMgrClass *memMgrSource) : StartOfUserArea(0)
    {
        // Initializes the MemNodeClass data members.
        Initialize(numBytesRequested, memMgrSource);
    }

    void *UserArea()
    {
        // Return a pointer to the user part of the memory block.
        return &StartOfUserArea;
    }

    void *SystemArea()
    {
        // Return a pointer to the header part of the memory block.
        return this;
    }
};

//-----------------------------------------------------------------------------
// MemNodeListClass
//
// Singly linked list class used as the memory pool for the blocks managed by
// the MemMgrClass.
//-----------------------------------------------------------------------------
class MemNodeListClass : public TicsBaseClass
{
  private:
    // Data

    // Pointer to the head of the linked list.
    MemNodeClass *Head;

    // The number of nodes in the list.
    int NumNodesInList;

  public:
    // Functions

    // Constructor.
    MemNodeListClass()
    {
        // Reset everything.
        Reset();
    }

    // Reset the memory block list.
    void Reset()
    {
        Head = 0;
        NumNodesInList = 0;
    }

    // Returns true if the list is empty.
    bool IsEmpty() { return NumNodesInList == 0; }

    // Adds a "deleted" node back into the memory pool. Used to recycle a freed up node.
    void Add(MemNodeClass *item);

    // Removes a block from the linked list memory pool. Used to allocate a node.
    MemNodeClass *Remove(int numBytesRequested);
};

//-----------------------------------------------------------------------------
// MemMgrClass
//
// The MemMgrClass manages a linked list of memory nodes of varying sizes.
//-----------------------------------------------------------------------------
class MemMgrClass : public TicsBaseClass
{
  private:
    // Data

    // The starting address of the array from which memory nodes are created.
    char *MemoryStart;

    // The ending address of the array from which memory nodes are created.
    char *MemoryEnd;

    // The current offset from the base of the array memory to the current free
    // area.
    int CurrentOffset;

    // The size of the memory array in bytes.
    int MemorySizeInBytes;

    // The number of bytes in the memory array that are available for block
    // creation.
    int NumBytesAvailable;

    // The memory block pool, a singly linked list.
    MemNodeListClass NodeList;

  private:
    // Functions

    // Returns a chunk of memory from the Tics memory area.
    MemNodeClass *AllocateFromMemory(int numBytesRequested);

    // Removes a block of memory of the requested size from the memory pool, if the proper size
    // block is found, otherwise 0 is returned.
    MemNodeClass *AllocateFromList(int numBytesRequested);

    // Returns the actual number of bytes needed to create a properly aligned memory block which
    // includes the header.
    int NumBytesToAllocate(int numBytesRequested);

  public:
    // Functions

    // Constructor
    MemMgrClass(void *memory, int memorySizeInBytes);

    // Allocates a memory block of the requested size.
    void *Allocate(int numBytesRequested);

    // Adds a memory block back into the memory pool.
    void DeAllocate(void *p);

    // Erase all of memory.
    void Erase(void);
};

//-----------------------------------------------------------------------------
// UserResetClass
//
// A member of a linked list of user reset functions. Users can have any
// number of reset functions. For example, a user might have a normal reset
// function that is called at startup to create tasks and perform
// initializations. Another might be a minimal, scaled down version of his
// application that can be started up in case of a catastrophic failure
// occurs to at least keep the system running at a reduced level.
//-----------------------------------------------------------------------------
class UserResetClass : public NodeClass
{
  public:
    // Data

    // IdNum is a user chosen number used to identify the Reset function.
    // When the user calls the Reset function he also specifies which number
    // reset function to use.
    int IdNum;

    // A pointer to a function to call at startup to perform task creation and
    // general initializations or during runtime, typically
    // after experiencing an unrecoverable error. If zero, it is assumed
    // that the user will do his task creations and initializations in
    // main() or a function called by main().
    UserResetType UserReset;

    // Functions
    UserResetClass()
    {
        // Zero to ID number.
        IdNum = 0;

        // Zero the reset function pointer.
        UserReset = 0;
    }
};

//-----------------------------------------------------------------------------
// UserReset list class.
//
// A list of user reset functions.
//-----------------------------------------------------------------------------
class UserResetListClass : public ListClass
{
  public:
    // Data

    // Functions
    void AddUserReset(UserResetClass *userReset) { Add((NodeClass *)userReset); }
};

//-----------------------------------------------------------------------------
// ResetMgrTaskClass
//
// Manages the resetting of all user tasks, data, and Tics system data.
// THe user calls this function to reset the entire system.
//-----------------------------------------------------------------------------
class ResetMgrTaskClass
{
  public:
    // Data
    UserResetListClass UserResetList;

    // Functions

    // THe user calls this function to reset the entire system, and
    // restart with the
    void Reset(void);
};

//-----------------------------------------------------------------------------
// TicsNameSpace External Definitions
//-----------------------------------------------------------------------------

// External objects.
extern MemMgrClass MemMgr;
extern FlagsClass TicsFlags;
extern MsgListClass ReadyList;
extern TaskListClass TaskList;
extern DelayListClass DelayList;
extern ListClass DeleteList;
extern TicsSystemTaskClass TicsSystemTask;
extern TaskClass *CurrentTask;
extern IdleTaskClass IdleTask;
extern FifoClass InterfaceFifo;
extern ErrorHandlerClass ErrorHandler;

// External functions.
TimerTickType ReadTickCount();
void CheckForSystemEvents();
void CheckForInterrupts();
void MemSet(void *dst, int numChars, char data);
void MemCopy(volatile void *dst, const volatile void *src, int numChars);
void Suspend();
bool DelayIsCorrect(TimerTickType delay);
void TrampolineToNewTask();
void Send(TaskClass *task, FifoClass *fifo, void *data);
void TargetInit();
StackType *GetTaskStackPointer();
void Schedule(TaskClass *task, bool inIsr = false);
int ModularSubtract(uintptr_t a, uintptr_t b, uintptr_t modulus);
int RoundUpToSizeofInt(int count);

//-----------------------------------------------------------------------------
// End TicsNameSpace.
//-----------------------------------------------------------------------------

}; // namespace TicsNameSpace

//-----------------------------------------------------------------------------
// Exposes the classes (and their inherited allocators) to the user cleanly.
//-----------------------------------------------------------------------------
using namespace TicsNameSpace;

//-----------------------------------------------------------------------------
// End guard
//-----------------------------------------------------------------------------
#endif // TicsHppGuard
