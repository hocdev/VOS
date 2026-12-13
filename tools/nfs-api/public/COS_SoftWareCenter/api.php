<?php
declare(strict_types=1);
ini_set('display_errors','0');
header('Content-Type: application/json; charset=utf-8');
header('X-Content-Type-Options: nosniff');
header('Cache-Control: no-store');
const BASE='https://linux.hocdev.com';
const PREFIX='/COS_SoftWareCenter/';
const REV='1710238809060';
function reply($value, int $status=200, string $message='success'): never {
    http_response_code($status);
    echo json_encode(['code'=>$status,'success'=>$status===200,'message'=>$message,'result'=>$value],
        JSON_UNESCAPED_SLASHES|JSON_UNESCAPED_UNICODE|JSON_INVALID_UTF8_SUBSTITUTE);
    exit;
}
set_exception_handler(function(Throwable $e){
    error_log('NFS API: '.$e->getMessage());
    reply(null,500,'Server configuration or database error');
});
function query(PDO $db,string $sql,array $args=[]): array {
    $s=$db->prepare($sql);
    $s->execute($args);
    return $s->fetchAll(PDO::FETCH_ASSOC);
}
function ids(array $r):array {
    foreach($r as $k=>$v) if($v!==null && preg_match('/^(id|pid)$|Id$|ID$/',$k)) $r[$k]=(string)$v;
    return $r;
}
function param(string $key,string $fallback=''):string {
    global $input;
    $v=$input[$key]??$fallback;
    if(!is_scalar($v)||strlen((string)$v)>4096) reply(null,400,'Invalid parameter');
    return trim((string)$v);
}
function ident(string $key):string {
    $v=param($key,param('id'));
    if(!preg_match('/^[0-9]{1,19}$/D',$v)) reply(null,400,'Invalid ID');
    return $v;
}
function page(array $rows,int $total):array {
    global $limit,$number;
    return ['records'=>$rows,'pages'=>(int)ceil($total/$limit),'total'=>$total,'current'=>$number,'size'=>$limit];
}
function imageUrl(?string $path,string $fallback=''):string {
    if($path && preg_match('~^[a-f0-9/]+$~iD',$path) && is_file(dirname(__DIR__).'/images_64/'.$path))
        return BASE.'/images_64/'.$path;
    return $fallback;
}
function state():PDO {
    static $s;
    if($s) return $s;
    $dir=getenv('NFS_STATE_DIR')?:'/var/lib/nfs-appstore';
    if(!is_dir($dir)||!is_writable($dir)) reply(null,503,'Private state directory unavailable');
    $s=new PDO('sqlite:'.$dir.'/state.sqlite');
    $s->exec('PRAGMA busy_timeout=4000;
        CREATE TABLE IF NOT EXISTS counts(kind TEXT,target TEXT,n INTEGER,PRIMARY KEY(kind,target));
        CREATE TABLE IF NOT EXISTS feedback(id INTEGER PRIMARY KEY,app TEXT,body TEXT,contact TEXT,created INTEGER);
        CREATE TABLE IF NOT EXISTS comments(id INTEGER PRIMARY KEY,softwareId TEXT,content TEXT,star INTEGER,commenttime INTEGER,likeNum INTEGER DEFAULT 0,approved INTEGER DEFAULT 0);
        CREATE INDEX IF NOT EXISTS by_app ON comments(softwareId,approved,commenttime);
        CREATE TABLE IF NOT EXISTS throttle(client TEXT PRIMARY KEY,expires INTEGER,n INTEGER)');
    return $s;
}
function writing():PDO {
    if($_SERVER['REQUEST_METHOD']!=='POST') reply(null,405,'POST required');
    $s=state();
    $now=time();
    $key=hash('sha256',($_SERVER['REMOTE_ADDR']??'local').':'.intdiv($now,60));
    $s->exec("DELETE FROM throttle WHERE expires<$now");
    query($s,'INSERT INTO throttle VALUES(?,?,1) ON CONFLICT(client) DO UPDATE SET n=n+1',[$key,$now+120]);
    if(query($s,'SELECT n FROM throttle WHERE client=?',[$key])[0]['n']>30) reply(null,429,'Too many requests');
    return $s;
}
if((int)($_SERVER['CONTENT_LENGTH']??0)>65536) reply(null,413,'Request too large');
$input=$_POST+$_GET;
if(str_contains($_SERVER['CONTENT_TYPE']??'','application/json')){
    $body=json_decode(file_get_contents('php://input',false,null,0,65537),true,32,JSON_BIGINT_AS_STRING);
    if(!is_array($body)) reply(null,400,'Invalid JSON');
    $input=$body+$input;
}
$path=defined('VOS_ENDPOINT') ? VOS_ENDPOINT : rtrim(parse_url($_SERVER['REQUEST_URI'],PHP_URL_PATH),'/');
if($path==='/softcenter-conf-server/getServerConfig'){
    $conf=parse_ini_file(__DIR__.'/ServerConfig.ini',true,INI_SCANNER_RAW)['ServerConfig1'];
    $conf['repoUrl']='linux.hocdev.com';
    echo json_encode($conf+['code'=>200,'success'=>true,'result'=>$conf,'data'=>$conf],JSON_UNESCAPED_SLASHES);
    exit;
}
if(!str_starts_with($path,PREFIX)) reply(null,404,'Unknown path');
$route=substr($path,strlen(PREFIX));
if($route==='api.php') reply(['service'=>'VOS App Store','revision'=>REV]);
if($route==='software/checkNet') reply(true);
if($route==='software/getRepoVersion'){header('Content-Type: text/plain');exit(REV);}
if($route==='sendMac_json.action') exit('{"result":"success"}');
if(preg_match('~^(db|backupImg)/[0-9]{1,19}/cdos$~D',$route,$m)){
    $name=$m[1]==='db'?'softcenterdbs.tar.gz':'images.tar.gz';
    $file=__DIR__.'/'.$m[1].'/'.$name;
    if(!is_file($file)) reply(null,503,'Archive missing');
    header('Content-Type: application/gzip');
    header('Content-Disposition: attachment; filename="'.$name.'"');
    header('Content-Length: '.filesize($file));
    readfile($file);
    exit;
}
if(in_array($route,['software/causer/getUserInfo','user/installHistory/getInstallData'],true))
    reply(null,501,'NFS cloud accounts are not connected');
if($route==='software/versionLog/getVersionLog') reply([]);
$limit=max(1,min(100,(int)param('pageSize','20')));
$number=max(1,min(100000,(int)param('pageNo','1')));
$offset=($number-1)*$limit;
$db=new PDO('sqlite::memory:');
foreach(['maincat'=>'cos_softwarecenter','apps'=>'softwarecenter2','drivers'=>'drivecenter2'] as $alias=>$file){
    $p=__DIR__.'/db/'.$file.'.db';
    if(!is_file($p)) reply(null,503,'Catalogue missing');
    $db->exec('ATTACH DATABASE '.$db->quote('file:'.$p.'?mode=ro').' AS '.$alias);
}
$db->exec('PRAGMA query_only=ON');
function listed(string $table,string $where='1',array $args=[]):array {
    global $db;
    return array_map('ids',query($db,"SELECT * FROM maincat.$table WHERE $where",$args));
}
function existsId(string $id,bool $drive=false):void {
    global $db;
    $table=$drive?'drivers.drive_info':'apps.isoftware';
    if(!query($db,"SELECT 1 FROM $table WHERE id=?",[$id])) reply(null,404,'Item unavailable');
}
switch($route){
case 'category/softwareCategory/queryAllList':
case 'drive/driveCategory/queryAllList':
    $rows=listed(str_starts_with($route,'drive')?'drive_category':'cos_software_category','1 ORDER BY show_seq');
    foreach($rows as &$r){
        $r['showSeq']=$r['show_seq'];
        $r['modifiedTime']=$r['modifiedtime']??0;
        $r['createdTime']=$r['createdtime']??0;
        $r['title']=$r['title']??$r['name'];
    }
    reply($rows);
case 'software/group/queryGroupById':
case 'software/group/queryDynamicGroup':
case 'software/group/queryAllList':
    $one=str_ends_with($route,'ById');
    $conditions=['1']; $args=[];
    if($one){$conditions[]='id=?';$args[]=ident('groupId');}
    foreach(['type'=>'type','isIndexShow'=>'is_index_show'] as $key=>$column){
        if(param($key)!==''){$conditions[]="$column=?";$args[]=param($key);}
    }
    $rows=listed('cos_software_group',implode(' AND ',$conditions),$args);
    foreach($rows as &$r){
        $r['isIndexShow']=$r['is_index_show'];
        foreach(['image','icon','checkedIcon'] as $key) $r[$key]=imageUrl($r[$key]);
    }
    reply($one?($rows[0]??null):$rows);
case 'software/advertise/queryAllList':
case 'software/recommend/queryListByType':
    $ad=str_contains($route,'advertise');
    $table=$ad?'cos_software_advertise':'cos_software_recommend';
    $filter=$ad?'a.status=1 ORDER BY a.orderno':'a.type=? ORDER BY a.createdTime DESC';
    $rows=query($db,"SELECT a.*,i.title softwareTitle,i.software packageName,i.iconPath,i.en_name entitle
        FROM maincat.$table a JOIN apps.isoftware i ON i.id=a.softwareId
        WHERE a.archId=1 AND $filter LIMIT $limit",$ad?[]:[param('type','1')]);
    foreach($rows as &$r) $r['img']=imageUrl($r['img'],$r['iconPath']);
    reply(array_map('ids',$rows));
case 'software/updateDownloadCount':
case 'drive/driveInfo/updateDownloadCount':
    $drive=str_starts_with($route,'drive');
    $id=ident($drive?'driveId':'softwareId');
    existsId($id,$drive);
    query(writing(),'INSERT INTO counts VALUES(?,?,1) ON CONFLICT(kind,target) DO UPDATE SET n=n+1',[$drive?'drive':'app',$id]);
    reply(true);
case 'software/comment/add':
case 'software/feedback/add':
    if($_SERVER['REQUEST_METHOD']!=='POST') reply(null,405,'POST required');
    $body=param('content',param('feedback'));
    if($body===''||strlen($body)>3000) reply(null,400,'Invalid content');
    $s=writing();
    if($route==='software/comment/add'){
        $id=ident('softwareId'); existsId($id);
        query($s,'INSERT INTO comments(softwareId,content,star,commenttime) VALUES(?,?,?,?)',
            [$id,$body,max(0,min(5,(int)param('star'))),time()*1000]);
    } else query($s,'INSERT INTO feedback(app,body,contact,created) VALUES(?,?,?,?)',
        [param('softwareId'),$body,param('contact'),time()]);
    reply(true);
case 'software/comment/getCommentsBySoftwareId':
    $id=ident('softwareId');
    $s=state();
    $filter='FROM comments WHERE approved=1 AND softwareId=?';
    $rows=query($s,"SELECT id,softwareId,content,star,commenttime,likeNum,'Guest' username $filter ORDER BY commenttime DESC LIMIT $limit OFFSET $offset",[$id]);
    foreach($rows as &$r) $r['content']=htmlspecialchars($r['content'],ENT_QUOTES|ENT_SUBSTITUTE);
    reply(page(array_map('ids',$rows),query($s,"SELECT count(*) n $filter",[$id])[0]['n']));
case 'software/comment/updateLikeNum':
    $s=writing();
    query($s,'UPDATE comments SET likeNum=likeNum+1 WHERE approved=1 AND id=?',[ident('commentId')]);
    if(!$s->query('SELECT changes()')->fetchColumn()) reply(null,404,'Comment unavailable');
    reply(true);
}
$drive=str_starts_with($route,'drive/');
$from=$drive?'drivers.drive_info i LEFT JOIN maincat.drive_category c ON c.id=i.category_id':
    'apps.isoftware i LEFT JOIN maincat.cos_software_category c ON c.id=i.categoryId';
$fields=$drive?'i.*,i.drive_name driveName,i.package_name packageName,i.category_id categoryId,
    i.create_date createDate,i.auth_date authDate,i.cert_no certNo,c.name categoryName':
    'i.*,i.software packageName,i.en_name entitle,i.long_desc description,i.en_desc endescription,
    i.presenter persenter,c.title categoryName,c.entitle categoryNameEN';
$where=['1']; $args=[]; $single=false; $paged=false;
$order='i.totalDownloadedCount DESC,i.id';
switch($route){
case 'software/getSoftwareById':
    $single=true;
    $where[]='i.id=?'; $args[]=ident('softwareId');
    break;
case 'software/hotapp/queryTop6List':
    $limit=6;
    break;
case 'software/hotapp/queryAllList':
    if(!param('pageSize')) $limit=100;
    break;
case 'software/group/queryTop4SoftwareListByGroupId':
case 'software/group/queryTop6SoftwareListByGroupId':
case 'software/group/querySoftwareListByGroupId':
case 'software/group/querySoftwarePageListByGroupId':
    $where[]='i.id IN (SELECT softwareId FROM maincat.cos_software_group_software WHERE groupId=?)';
    $args[]=ident('groupId');
    $paged=str_contains($route,'PageList');
    if(str_contains($route,'Top4')) $limit=4;
    elseif(str_contains($route,'Top6')) $limit=6;
    elseif(!$paged&&!param('pageSize')) $limit=200;
    break;
case 'software/queryPageListByCategoryId':
case 'drive/driveInfo/queryPageListByCategoryId':
case 'software/searchSoftware':
case 'drive/driveInfo/searchDrive':
    $paged=true;
    $cat=param('categoryId');
    if(!in_array($cat,['','0','-1'],true)){
        $where[]=$drive?'i.category_id=?':'i.categoryId=?'; $args[]=ident('categoryId');
    }
    $term=param('keyword',param('keyWord',param('name')));
    if($term!==''){
        if(strlen($term)>256) reply(null,400,'Keyword too long');
        $cols=$drive?['drive_name','model','package_name','company']:['title','en_name','software'];
        $checks=[];
        foreach($cols as $col){$checks[]="instr(lower(i.$col),lower(?))>0";$args[]=$term;}
        $where[]='('.implode(' OR ',$checks).')';
    }
    if(param('sort')==='1') $order=$drive?'i.create_date DESC,i.id':'i.checkedTime DESC,i.id';
    if(param('sort')==='2') $order=$drive?'i.star DESC,i.id':'i.score DESC,i.id';
    break;
default: reply(null,404,'Unknown API route');
}
$filter=" FROM $from WHERE ".implode(' AND ',$where);
$rows=query($db,"SELECT $fields $filter ORDER BY $order LIMIT $limit OFFSET $offset",$args);
$dir=getenv('NFS_STATE_DIR')?:'/var/lib/nfs-appstore';
$counts=[];
if(is_file($dir.'/state.sqlite')&&$rows){
    $marks=implode(',',array_fill(0,count($rows),'?'));
    $counts=array_column(query(state(),"SELECT target,n FROM counts WHERE kind=? AND target IN ($marks)",
        array_merge([$drive?'drive':'app'],array_column($rows,'id'))),'n','target');
}
foreach($rows as &$r){
    $r=ids($r);
    $r['totalDownloadedCount']=(int)$r['totalDownloadedCount']+($counts[$r['id']]??0);
    $r['archIds']='1';
    if(!$drive){
        $r['entitle']=$r['entitle']?:$r['title'];
        $r['softwareId']=$r['id'];
        $r['descripion']=$r['description'];
        $r['imgList']=[]; $r['relatedList']=[];
    } else $r['driveId']=$r['id'];
}
unset($r);
if($single){
    if(!$rows) reply(null,404,'Application unavailable');
    $app=$rows[0];
    $extra=query($db,'SELECT * FROM maincat.cos_software WHERE id=?',[$app['id']]);
    if($extra) $app+=ids($extra[0]);
    foreach(query($db,'SELECT url FROM maincat.cos_software_image WHERE softwareid=?',[$app['id']]) as $img){
        $url=imageUrl($img['url']);
        if($url) $app['imgList'][]=$url;
    }
    $app['relatedList']=array_map('ids',query($db,"SELECT $fields FROM $from WHERE i.categoryId=? AND i.id<>? ORDER BY i.totalDownloadedCount DESC LIMIT 6",[$app['categoryId'],$app['id']]));
    reply($app);
}
reply($paged?page($rows,query($db,"SELECT count(*) n $filter",$args)[0]['n']):$rows);
