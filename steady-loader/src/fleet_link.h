/* Fleet Board <-> Steady Loader: the link between the board (which decides what is dug where, and which trucks it
 * goes into) and the loader mod (which drives the loader). Plain C, so either side can be built on its own.
 *
 * fleet_board.dll exports the two functions below. Steady Loader looks them up once (GetModuleHandleA +
 * GetProcAddress, see steady_loader_link/board_link.h); when the board is not installed it runs as before, from its
 * own keys. Call both from the game's main thread (ML_TICK).
 *
 *   FleetBoardLoaderOrder(name, &order)   what the board wants of the loader `name` ("large_loader_2"). Returns 1 and
 *                                         fills `order` when the board has a job for it, 0 when not (then: run as you
 *                                         would without the board).
 *   FleetBoardLoaderReport(name, &report) what the loader is doing, every tick or whenever it changes. Set
 *                                         `done_truck` once, the tick a truck has had its last bucket: the board then
 *                                         sends that truck to its dump place.
 */
#ifndef FLEET_LINK_H
#define FLEET_LINK_H
#ifdef __cplusplus
extern "C" {
#endif

#define FLEET_LINK_VERSION 1
#define FLEET_MAX_TRUCKS 8

typedef struct FleetLoaderTruck {
    char name[48];           /* "hauler_2" */
    int ready;               /* 1: standing at the load place, parked, waiting for buckets. 0: on its way or gone */
    int buckets_wanted;      /* buckets this truck still wants (counts down as the loader reports them) */
} FleetLoaderTruck;

typedef struct FleetLoaderOrder {
    int version;             /* FLEET_LINK_VERSION */
    unsigned order_version;  /* goes up whenever the job changes (a new dig place, trucks added...): re-read the rest */
    int active;              /* 1: dig and load. 0: the job is stopped or paused: stand still, bucket carried */
    char job[48];            /* the job's name, for messages */
    /* the dig place, plan view (x, z) in the game's metres; heading in radians, x left, z forward at 0, left + */
    double dig_x, dig_z, dig_heading;
    int has_grade; double grade_y;   /* 1: cut to this height. 0: the ground where the bucket first meets it */
    /* where the trucks stand: their front, facing the way they drive in (the bed is behind) */
    double load_x, load_z, load_heading;
    int buckets_per_truck;
    int truck_count; FleetLoaderTruck trucks[FLEET_MAX_TRUCKS];
} FleetLoaderOrder;

typedef struct FleetLoaderReport {
    int version;             /* FLEET_LINK_VERSION */
    char state[64];          /* "digging", "going to the truck", "full, waiting for a truck"... shown on the board */
    double bucket_kg;        /* what is in the bucket now */
    char loading[48];        /* the truck it is loading now ("" none) */
    int buckets_in;          /* buckets that truck has had so far */
    char done_truck[48];     /* set for ONE report when a truck is full: the board sends it off */
    char problem[96];        /* "" or why it stopped: "cannot get lined up with the pile" */
} FleetLoaderReport;

typedef int (*FleetBoardLoaderOrderFn)(const char* loader, FleetLoaderOrder* out);
typedef void (*FleetBoardLoaderReportFn)(const char* loader, const FleetLoaderReport* report);
/* FleetBoardDigGrade(name, &slope): 1 when the dig place is to be dug on grade: the bucket's edge holds the order's grade_y
 * (or, without one, the ground at the pile's foot), rising `slope` m per m along the dig line, and does not follow the ground
 * up or down. 0: dig as the ground lies. A separate function, so a board without it and a loader that never asks both work. */
typedef int (*FleetBoardDigGradeFn)(const char* loader, double* slope);
/* FleetBoardDigAdvance(name, by, &x, &z): the face has gone back as it was dug (the pile's foot further along the dig line at
 * every dig): the loader asks to move its job's dig place `by` m along its own heading (on into the face only:
 * `by` under 0 is refused).
 * 1: the board has moved it (x, z: where it is now; the order says so too, and it is not a new dig place: the loader goes on
 * from there without stopping). 0: it stays (the ground there, no ore there, too far from the load place...). Looked up like
 * FleetBoardDigGrade: a loader with a board without it does not move the place. */
typedef int (*FleetBoardDigAdvanceFn)(const char* loader, double by, double* x, double* z);

/* ---- excavators (optional: both looked up with GetProcAddress, so a board or a loader without them simply has none) ----
 * Steady Loader can also work an excavator that stands at a job's dig place: it digs, swings to the truck at the load place,
 * empties the bucket over its body and swings back; it never drives the excavator's tracks. Which of the machine's controls
 * works which joint, which way and how fast is found by a setup run (each control moved a little, the joints watched). The
 * board keeps what it found with its plan, and starts a job whose loader is an excavator only once that is done.
 *
 *   FleetBoardDiggerGet(name, &setup)   1 and fills `setup` when the board has one for that machine (or asks for one: state
 *                                       FLEET_DIGGER_ASKED), 0 when not.
 *   FleetBoardDiggerPut(name, &setup)   how the setup run goes, and at its end what it found (state DONE) or why not (FAILED).
 */
#define FLEET_DIGGER_NONE 0      /* never set up */
#define FLEET_DIGGER_ASKED 1     /* the board asks for a setup run (a job started with it not set up, or Set up pressed) */
#define FLEET_DIGGER_RUNNING 2
#define FLEET_DIGGER_DONE 3
#define FLEET_DIGGER_FAILED 4
typedef struct FleetDiggerSetup {
    int version;             /* FLEET_LINK_VERSION */
    int state;               /* FLEET_DIGGER_* */
    char kind[48];           /* what the machine is built as ("drm_ex55"): a setup is not used on a machine of another kind */
    int input[4];            /* the control that works the swing, boom, stick, bucket: its number in the machine's list (-1 none) */
    double sign[4];          /* +1: a positive input makes that joint's angle (as Steady Loader measures it) grow; -1 the other way */
    double rate[4];          /* rad/s at a full input */
    double bucket_open, bucket_curl;   /* the bucket's angle at its two stops, rad */
    double reach_min, reach_max;       /* m from the swing's centre at which it can empty the bucket */
    double tail;             /* m: how far the house's tail swings out (a truck must stand further off than that) */
    char note[128];          /* what it found, or why it failed */
} FleetDiggerSetup;
typedef int (*FleetBoardDiggerGetFn)(const char* machine, FleetDiggerSetup* out);
typedef void (*FleetBoardDiggerPutFn)(const char* machine, const FleetDiggerSetup* in);

/* Plans: where a machine means to go in the next seconds, so that each keeps out of the other's way. Newer builds only: each
 * side looks these up on its own (like FleetBoardDigGrade) and does without them when they are not there. FLEET_LINK_VERSION
 * and the structs above are not changed by them.
 *   FleetBoardPutPlan(loader, &plan)     the loader's plan: the line its front will drive, `t` the seconds from now it gets to
 *                                        each point, and the ground it works on (a circle). Every few ticks; count 0: it stands.
 *                                        The board's trucks give way to it.
 *   FleetBoardGetPlan(loader, i, &plan)  the i-th (0, 1...) truck plan near that loader: the line its front will drive before it
 *                                        next stops (where it gives way to the loader, say), with times. 0: there is no i-th.
 * A reader reads only min(plan.size, its own sizeof(FleetPlan)) bytes and takes count no larger than its own FLEET_PLAN_PTS;
 * the loader sets out->size to its own sizeof(FleetPlan) before FleetBoardGetPlan, and the board writes no more than that. So
 * either side may grow FleetPlan later. */
#define FLEET_PLAN_PTS 48
typedef struct FleetPlanPt { float x, z, t; } FleetPlanPt;
typedef struct FleetPlan {
    int size;                /* sizeof(FleetPlan) as the writer built it */
    char name[48];           /* the machine */
    float zone_x, zone_z, zone_r;   /* the ground it works on; zone_r 0: none */
    float half_width;        /* half its body's width, m */
    int count; FleetPlanPt pts[FLEET_PLAN_PTS];
} FleetPlan;
typedef void (*FleetBoardPutPlanFn)(const char* loader, const FleetPlan* plan);
typedef int (*FleetBoardGetPlanFn)(const char* loader, int i, FleetPlan* out);

/* The way into the loader's load place, and a truck that stands waiting for the loader. Newer builds only: looked up like the
 * plans, and a side without it does without.
 *   FleetBoardLoadWay(loader, &way)  1 and fills `way` while the loader has a job: the line the trucks drive in on to the job's
 *                                    load place (its drawn way in; else the way the last truck there planned, its back-in
 *                                    included; else the truck's body on the mark and a little either side), and the truck, if any,
 *                                    that stands still because this loader is in its way, with how long it has stood and where
 *                                    it is to go next. A loader that stands waiting keeps off both, and moves clear for the truck.
 * The caller sets out->size to its own sizeof(FleetLoadWay); the board writes no more than that, and sets version. */
#define FLEET_WAY_VERSION 1
#define FLEET_WAY_PTS 40
typedef struct FleetLoadWay {
    int size;                /* sizeof(FleetLoadWay) as the caller built it */
    int version;             /* FLEET_WAY_VERSION */
    float half_width;        /* half the trucks' width, m */
    int count; FleetPlanPt pts[FLEET_WAY_PTS];   /* the way in, ending on the load place (t: 0) */
    char waiter[48];         /* the truck that stands waiting for this loader ("" none) */
    float waited;            /* how long it has stood so, s */
    int waiter_count; FleetPlanPt waiter_pts[FLEET_WAY_PTS];   /* where it is to go from where it stands (t: 0) */
} FleetLoadWay;
typedef int (*FleetBoardLoadWayFn)(const char* loader, FleetLoadWay* out);

/* Keep-out zones the user drew on the board's map: no machine goes there, the loader and the excavator included. Newer builds only:
 * looked up like the plans, and a side without it does without (an old loader never asks; an old board has no such export).
 *   FleetBoardKeepOuts(i, &zone)  1 and fills `zone` with the i-th (0, 1...) zone that is switched on, 0: there is no i-th.
 * The caller sets out->size to its own sizeof(FleetKeepOut); the board writes no more than that, and sets version. `seq` goes up
 * whenever any zone changes (all of them: re-read them then). A zone with more corners than FLEET_KEEPOUT_PTS comes as the box
 * round it (corners: 4), so what is sent always covers the zone. */
#define FLEET_KEEPOUT_VERSION 1
#define FLEET_KEEPOUT_PTS 64
#define FLEET_KEEPOUT_MAX 200   /* zones on a board at most: i runs 0 .. FLEET_KEEPOUT_MAX-1 */
typedef struct FleetKeepOut {
    int size;                /* sizeof(FleetKeepOut) as the caller built it */
    int version;             /* FLEET_KEEPOUT_VERSION */
    unsigned seq;            /* the zones' version: the same while none changes */
    int id;                  /* the zone's number on the board */
    char name[48];
    int count; float x[FLEET_KEEPOUT_PTS], z[FLEET_KEEPOUT_PTS];   /* its corners, plan view, in order round it */
} FleetKeepOut;
typedef int (*FleetBoardKeepOutsFn)(int i, FleetKeepOut* out);

#ifdef __cplusplus
}
#endif
#endif
