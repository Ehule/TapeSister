/* The native writer owns the TSR, pages and canonical audio. The editable
   libraries are normal user files, preserved on an in-place project save. */
static const char collect_header[]="TAPESISTER_PERFORMANCE 1\n";
static int collect_check(const char *folder,char *root,size_t capacity,char *error,size_t n)
{
    char index[1200],full[1200],line[1200],relative[1024];
    if(!project_archive_join(index,sizeof index,folder,"performance.tsc") ||
       !project_archive_join(root,capacity,folder,"Performance"))
        return collect_error(error,n,"Performance path too long",folder);
    if(collect_kind(index)!=COLLECT_FILE || collect_kind(root)!=COLLECT_DIR)
        return collect_error(error,n,"Restore performance.tsc and Performance",path_basename(folder));
    static const char *const dirs[]={"Captures","Instruments","Evolution","Media"};
    for(size_t i=0;i<sizeof dirs/sizeof *dirs;i++)
        if(!collect_inside(root,dirs[i],full,sizeof full,COLLECT_DIR))
            return collect_error(error,n,"Missing folder",dirs[i]);
    FILE *f=fopen(index,"rb");
    if(!f)return collect_error(error,n,"Cannot open","performance.tsc");
    unsigned count=0,expected;int ended=0;
    int ok=fgets(line,sizeof line,f) && !strcmp(line,collect_header);
    while(ok && fgets(line,sizeof line,f)){
        unsigned long long bytes,hash;
        uint64_t actual,checksum;
        char extra;
        if(sscanf(line,"END %u %c",&expected,&extra)==1){
            ended=count==expected && fgetc(f)==EOF && !ferror(f);break;
        }
        if(!strchr(line,'\n') || sscanf(line,"FILE %20llu %16llx %1023[^\r\n]",&bytes,&hash,relative)!=3){
            ok=0;break;
        }
        if(!ts_save_io_stage("Checking performance",relative) ||
           !collect_inside(root,relative,full,sizeof full,COLLECT_FILE) ||
           !collect_stream(full,NULL,&actual,&checksum) || bytes!=actual || hash!=checksum){
            fclose(f);return collect_error(error,n,"Missing or changed",relative);
        }
        count++;
    }
    fclose(f);
    return (ok && ended) || collect_error(error,n,"Invalid inventory","performance.tsc");
}
static int collect_library_busy(void){return evo.job.thread!=NULL;}
static int collect_preflight(const char *path,char *root,size_t capacity,char *error,size_t n)
{
    root[0]=0;
    char folder[1024],file[1200],line[1024];
    if(!parent_directory_of(path,folder,sizeof folder))strcpy(folder,".");
    if(!project_archive_join(file,sizeof file,folder,"manifest.txt"))
        return collect_error(error,n,"Path too long",path_basename(path));
    /* Bind to the named native project. A lost index and a lost folder
       together must not silently substitute the receiving profile. */
    int collected=0;
    FILE *manifest=fopen(file,"rb");
    if(manifest){
        if(fgets(line,sizeof line,manifest) && !strcmp(line,"TAPESISTER_PROJECT 3\n") &&
           fgets(line,sizeof line,manifest) && !strncmp(line,"project=",8)){
            line[strcspn(line,"\r\n")]=0;
            if(!strcmp(line+8,path_basename(path))){
                while(fgets(line,sizeof line,manifest)){
                    if(!strcmp(line,"performance=1\n")){collected=1;break;}
                }
            }
        }
        fclose(manifest);
    }
    if((collected || *collect_library) && collect_library_busy())
        return collect_error(error,n,"Finish growing the family first","F11");
    if(!collected)return 1;
    if(strlen(folder)+36>=capacity)return collect_error(error,n,"Move to a shorter path",path_basename(folder));
    return collect_check(folder,root,capacity,error,n);
}

/* Park the musician's ordinary session while a collected library is open.
   In particular, an I/G number never falls back to the profile of the host. */
static PersonalLibrary home_personal;
static EvolutionLibrary home_evolution;
static void collect_switch_library(SDL_AudioDeviceID device,AudioState *audio,const char *root)
{
    collect_clear(&collect_picker);
    if(!strcmp(root,collect_library))return;
    evo_stop(device,audio);
    if(device)SDL_LockAudioDevice(device);
    audio->personal=(PersonalVoice){0};
    if(device)SDL_UnlockAudioDevice(device);
    personal.open=personal.key=personal.drag=personal.edit=evo.open=0;
    if(!*collect_library){
        home_personal=personal;home_evolution=evo;
    }else{
        ts_sample_free(&personal.source);ts_sample_free(&evo.donor);
    }
    SDL_strlcpy(collect_library,root,sizeof collect_library);
    if(*root){
        personal=(PersonalLibrary){0};
        evo=(EvolutionLibrary){.seed=1,.distance=50,.locks=EVO_GAPS};
        project_archive_join(personal.root,sizeof personal.root,root,"Instruments/");
        project_archive_join(evo.root,sizeof evo.root,root,"Evolution/");
        evo_browse(0);
    }else{
        personal=home_personal;evo=home_evolution;
        home_personal=(PersonalLibrary){0};home_evolution=(EvolutionLibrary){0};
        if(personal.source.data){
            if(device)SDL_LockAudioDevice(device);
            audio->personal.source=&personal.source;
            if(device)SDL_UnlockAudioDevice(device);
            personal_apply(device,audio);
        }
    }
}
static void collect_release_libraries(void)
{
    collect_clear(&collect_picker);
    ts_sample_free(&home_personal.source);
    ts_sample_free(&home_evolution.donor);
}
static int collect_notes(PerformanceCopy *c)
{
    char path[1024];
    if(!project_archive_join(path,sizeof path,c->root,"START HERE.txt"))return 0;
    FILE *f=fopen(path,"wbx");if(!f)return 0;
    int ok=fprintf(f,"TapeSister / %s\n\n"
        "Move this whole project folder. Keep performance.tsc beside the TSR.\n"
        "Open %s.tsr in TapeSister with Collect Performance support.\n"
        "Open Gallery > Sequencer to play the collected set.\n\n"
        "F11 > Instruments and F11 > Evolution use the libraries in this folder.\n"
        "Save New, Grow and votes stay here while the set is open.\n"
        "For a score, open Counterweight and drop a .cwscore from Captures on it.\n"
        "Choose F2 > Replay. Replay uses the current sound, key and tempo.\n"
        "A paired WAV preserves the recorded sound. KEEP originals are also in Captures.\n\n"
        "Normal Save keeps this folder. To make a new portable version, use Collect again.\n"
        "Open another ordinary project or use New to return to your usual libraries.\n"
        "Audio devices, network settings and external applications stay on each machine.\n",
        c->set.name,path_basename(c->destination))>0;
    return !fclose(f) && ok;
}
#ifdef __linux__
#include <fcntl.h>
/* glibc hides this declaration when the build requests POSIX. */
#ifndef RENAME_NOREPLACE
#define RENAME_NOREPLACE 1
extern int renameat2(int,const char *,int,const char *,unsigned int);
#endif
#endif
static int collect_publish(const char *source,const char *target)
{
#ifdef _WIN32
    return MoveFileExA(source,target,MOVEFILE_WRITE_THROUGH)!=0;
#elif defined(__linux__)
    return renameat2(AT_FDCWD,source,AT_FDCWD,target,RENAME_NOREPLACE)==0;
#else
    return collect_kind(target)==COLLECT_MISSING && !rename(source,target);
#endif
}
static int collect_build(ProjectSaveWorker *w)
{
    PerformanceCopy *c=w->collect;
    const char *name=path_basename(c->destination);
    char stage[1024],bundle[1024],path[1024],next[1024];
    if(snprintf(stage,sizeof stage,"%s/.ts-collect-%llu",c->parent,
                (unsigned long long)SDL_GetPerformanceCounter())>=(int)sizeof stage ||
       archive_mkdir(stage))return collect_error(w->error,sizeof w->error,"Cannot create staging folder",name);
    SDL_strlcpy(w->archive_root,stage,sizeof w->archive_root);
    if(!collect_dir(stage,"Project",next,sizeof next) ||
       !project_archive_join(bundle,sizeof bundle,next,name) ||
       snprintf(w->path,sizeof w->path,"%s/%s.tsr",bundle,name)>=(int)sizeof w->path ||
       !collect_dir(stage,"Performance",c->root,sizeof c->root) ||
       !collect_dir(c->root,"Instruments",path,sizeof path) ||
       !collect_dir(c->root,"Evolution",path,sizeof path) ||
       !collect_dir(c->root,"Captures",path,sizeof path) ||
       !collect_dir(c->root,"Media",path,sizeof path) ||
       !project_archive_join(path,sizeof path,stage,"performance.tsc"))
        return collect_error(w->error,sizeof w->error,"Check destination length and permissions",name);
    c->index=fopen(path,"wbx");
    if(!c->index)return collect_error(w->error,sizeof w->error,"Cannot write inventory",name);
    int ok=fputs(collect_header,c->index)>=0 && collect_choices(w) && collect_map_media(w,NULL);
    char *visual=w->state.mandala.video_path;
    if(ok && visual[0]){
        char relative[1024];
        ok=collect_visual(w,visual,collect_kind(visual)==COLLECT_DIR,relative,sizeof relative);
        if(ok)SDL_strlcpy(visual,relative,sizeof w->state.mandala.video_path);
    }
    if(ok)ok=fprintf(c->index,"END %u\n",c->files)>0;
    if(fclose(c->index))ok=0;
    c->index=NULL;
    if(!ok || !collect_notes(c))return 0;
    w->control.collected_performance=1;
    if(!ts_sample_pages_save_project_controlled(&w->pages,w->active,w->record,&w->state,w->path,
                                                &w->control,w->error,sizeof w->error))return 0;
    /* The native commit was to private storage. Escape still cancels until
       the last verification and the single publication below. */
    w->control.committing=0;
    if(!project_archive_join(next,sizeof next,bundle,"Performance") || rename(c->root,next) ||
       !project_archive_join(next,sizeof next,bundle,"performance.tsc") || rename(path,next))return 0;
    if(!collect_check(bundle,c->root,sizeof c->root,w->error,sizeof w->error) ||
       !ts_save_io_stage("Publishing performance",name))return 0;
    w->control.committing=1;
    if(!collect_publish(bundle,c->destination))
        return collect_error(w->error,sizeof w->error,"Choose a new writable folder",name);
    return 1;
}
static int collect_write(ProjectSaveWorker *w)
{
    TsSaveControl *previous=ts_save_io_bind(&w->control);
    int ok=collect_build(w);
    if(!ok){
        if(w->control.was_cancelled)snprintf(w->error,sizeof w->error,"Collection cancelled / source unchanged");
        else if(!w->error[0])snprintf(w->error,sizeof w->error,"Cannot collect / check destination and free space");
    }
    ts_save_io_bind(previous);
    return ok;
}
